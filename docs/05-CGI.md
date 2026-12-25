# CGI

Um ficheiro estático é sempre igual. Com CGI, o servidor **executa um programa**
e envia o que ele escrever. O acordo (RFC 3875) é este:

| O script recebe | Por onde |
|---|---|
| método, query, cabeçalhos | variáveis de ambiente |
| corpo do pedido | `stdin`, até ao fim |

| O script devolve | Por onde |
|---|---|
| cabeçalhos, linha vazia, corpo | `stdout` |

```python
print("Content-Type: text/plain")
print()
print("olá")
```

Qualquer linguagem que leia `stdin` e escreva `stdout` serve. Acrescentar uma é
acrescentar uma linha à configuração: `cgi_path .pl /usr/bin/perl;`

## As chamadas de sistema

**`pipe()`** cria um tubo de sentido único com duas pontas: `[0]` lê, `[1]`
escreve. Precisamos de dois tubos, um em cada direção.

**`fork()`** duplica o processo. Devolve 0 no filho e o número do filho no pai. É
preciso porque o `execve()` substitui o programa atual: sem `fork()`, o servidor
desaparecia. O enunciado só permite `fork()` para isto.

**`dup2(a, b)`** faz com que `b` passe a ser uma cópia de `a`. O script escreve no
descritor 1 sem saber que é um pipe.

**`chdir()`** muda para a pasta do script, para ele poder abrir `data.txt` com um
caminho relativo.

**`execve()`** troca o programa do processo pelo interpretador. Se correr bem,
nunca volta.

**`waitpid()`** recolhe o filho depois de ele morrer.

## CgiProcess::start()

```mermaid
flowchart TD
    A[openPipes: 4 descritores] --> B[fork]
    B -->|filho| C[dup2 para 0 e 1]
    C --> D[chdir e execve]
    D -->|falhou| E[exit]
    B -->|pai| F[closeChildEnds]
    F --> G[setNonBlocking nas duas pontas do pai]
```

```
servidor                             script
_inputFd  ───────── pipe 1 ───────▶  _childInputFd  → stdin
_outputFd ◀──────── pipe 2 ────────  _childOutputFd ← stdout
```

Quatro detalhes que costumam correr mal:

1. **O pai fecha as pontas do filho.** O `read()` só devolve 0 quando *todas* as
   pontas de escrita estiverem fechadas. Se o pai guardasse a sua, ficava à
   espera de si próprio.
2. **Só as pontas do pai são não bloqueantes.** `O_NONBLOCK` pertence ao pipe
   aberto, não ao número. Se a ligássemos na ponta do filho, o `print()` do script
   falhava com o tubo cheio. Aconteceu durante o desenvolvimento, e quem o apanhou
   foi o teste `cgi_post`.
3. **`FD_CLOEXEC`.** Todos os descritores do servidor se fecham sozinhos no
   `execve()`. Sem isso, o script herdava os sockets dos outros clientes. As
   cópias feitas por `dup2()` não têm essa marca, por isso o 0 e o 1 sobrevivem.
4. **Tudo é preparado antes do `fork()`.** `argv` e `envp` pedem memória. Se isso
   falhasse já no filho, a exceção subia até ao ciclo principal e o filho passava
   a ser um segundo servidor.

## Sem bloquear

Os dois pipes entram na lista do `poll()`, ao lado dos sockets:

- `POLLOUT` no pipe de entrada → `feedCgi()` → `writeInput()`: um `write()`.
  Depois do último byte, fecha o pipe. É assim que o script vê o fim do corpo.
- `POLLIN` no pipe de saída → `readCgi()` → `readOutput()`: um `read()`. Quando
  devolve 0, o script acabou.

Um pipe leva cerca de 64 KB. Se escrevêssemos o corpo todo e só depois lêssemos,
um script que escreve antes de ler parava o par: nós à espera que ele lesse, ele
à espera que nós lêssemos. Com o `poll()` a vigiar os dois, isso não acontece.

## Variáveis de ambiente

`buildCgiEnvironment()`. As mais importantes:

| Variável | Valor |
|---|---|
| `REQUEST_METHOD` | `GET` |
| `QUERY_STRING` | o que vem depois do `?`, sem descodificar |
| `CONTENT_LENGTH` | tamanho do corpo, já sem os chunks |
| `CONTENT_TYPE` | tipo do corpo |
| `SCRIPT_NAME` | caminho no URL |
| `SCRIPT_FILENAME` | nome do ficheiro; basta o nome, porque o script corre na sua pasta |
| `SERVER_NAME`, `SERVER_PORT` | a quem o cliente se ligou |
| `REMOTE_ADDR` | IP do cliente |
| `REDIRECT_STATUS` | `200`; o `php-cgi` recusa-se a correr sem ela |
| `HTTP_COOKIE`, `HTTP_USER_AGENT`, ... | cada cabeçalho do pedido |

O cabeçalho `Proxy` é deixado de fora: transformar-se-ia em `HTTP_PROXY`, que
muitos programas usam para escolher por onde passa o seu tráfego (falha
conhecida como *httpoxy*).

## Da saída à resposta

`parseCgiOutput()` lê linha a linha até à linha vazia:

- `Status: 404` escolhe o código;
- `Location:` sem `Status` dá 302;
- `Content-Length` limita o corpo; sem ele, o corpo vai até ao fim;
- `Connection`, `Transfer-Encoding`, `Date` e `Server` são ignorados, porque
  pertencem ao servidor;
- o resto passa para a resposta, incluindo vários `Set-Cookie`.

Se nunca aparecer a linha vazia, o script rebentou: 502.

## Quando corre mal

| Situação | O que acontece |
|---|---|
| o ficheiro não existe | 404, sem `fork()` |
| `pipe()` ou `fork()` falham | 500 |
| o interpretador não existe | o filho sai, não há saída: 502 |
| erro de sintaxe no script | igual: 502 |
| ciclo infinito | 5 s, `SIGKILL`: 504 |
| o script não lê o corpo | o `write()` falha, fecha-se a entrada, lê-se a resposta |
| escreve sem parar | aos 128 MB: 502 |
| o cliente desliga | `delete client` → `~CgiProcess()` → `stop()` |

## Zombies

Um processo que morre fica na tabela do sistema até o pai perguntar por ele. É um
*zombie*. `stop()` faz sempre `kill()` e `waitpid()`.

Este `waitpid()` não tem `WNOHANG`, mas não bloqueia: `SIGKILL` não pode ser
ignorado, e o filho morre logo.

> Consequência: um script que feche o `stdout` e queira continuar a trabalhar é
> morto nesse momento. Um script que deixe outro programa a segurar o `stdout`
> chega aos 5 s e dá 504. São limites conhecidos.

## Sessões

O servidor não sabe o que é uma sessão. O `session.py`:

1. lê `HTTP_COOKIE`;
2. se não houver identificador, inventa um;
3. guarda o contador num ficheiro com esse nome;
4. envia `Set-Cookie: sid=...`.

O browser devolve o cookie no pedido seguinte. O servidor só transporta os dois
cabeçalhos.
