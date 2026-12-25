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

**`kill()`** envia um sinal a um processo. Usamos `SIGKILL`, que não pode ser
ignorado.

## CgiProcess::start()

```mermaid
flowchart TD
    A[openPipes: 4 descritores, já configurados] --> B[fork]
    B -->|filho| C[dup2 para 0 e 1]
    C --> D[chdir e execve]
    D -->|falhou| E[exit]
    A -->|falhou| X[HttpError 500, stop fecha os que abriram]
    B -->|pai| F[closeChildEnds]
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

## A memória

**O problema.** Guardamos a saída toda antes de responder. Um script com 100 MB
ocupa 100 MB. E vinte ao mesmo tempo?

**A ideia.** Há dois limites, e respondem a perguntas diferentes:

| Limite | Valor | Pergunta | Onde |
|---|---|---|---|
| `MAX_OUTPUT_SIZE` | 128 MB | quanto pode **um** script escrever? | `CgiProcess::readOutput()` |
| `MAX_BUFFERED_BYTES` | 256 MB | quanto podem ocupar **todos juntos**? | `Server::buildPollList()` |

**O primeiro limite** conta os bytes acabados de ler *antes* de os guardar:

```cpp
if (_output.size() + received > MAX_OUTPUT_SIZE)
	throw HttpError(502);
_output.append(buffer, received);
```

Com 128 MB certos, passa. Com mais um byte, 502.

**O segundo limite** não recusa ninguém. Limita-se a não ler:

```cpp
const std::size_t clientBytes = _clients[i]->bufferedBytes();

bufferedBytes += clientBytes;
watchClient(
	_clients[i], clientBytes < SMALL_RESPONSE || bufferedBytes < MAX_BUFFERED_BYTES);
```

A soma vai crescendo de cliente em cliente, do mais antigo para o mais novo:

| Cliente | Tem guardado | Soma até aqui | Lemos o seu script? |
|---|---|---|---|
| 1 | 120 MB | 120 MB | sim |
| 2 | 100 MB | 220 MB | sim |
| 3 | 60 MB | 280 MB | não, espera |
| 4 | 0,1 MB | 280,1 MB | sim, é pequeno |

**O que acontece ao script que espera?** O pipe enche (cerca de 64 KB) e o `print()`
dele fica parado. Nada se perde. Quando o cliente 1 receber a resposta, a soma
desce e voltamos a ler. Se não descer dentro dos 5 segundos do CGI: 504.

**Porque passam os pequenos sempre?** Sem essa exceção, bastavam três clientes a
receber 128 MB muito devagar para que nenhum outro script fosse lido, nem um que só
escreve "olá". Quem guarda menos de 1 MB (`SMALL_RESPONSE`) nunca espera.

**Porque não usar o total?** Imagina vinte scripts com 13 MB cada: 260 MB. Se
parássemos todos, nenhum acabava e nenhum libertava memória. Com a soma por ordem,
o primeiro pode sempre avançar. Por isso o segundo limite tem de ser maior do que o
primeiro.

### Quanto ocupa de facto?

Medido com `VmHWM`, o máximo que o processo ocupou:

| Situação | Sem o limite comum | Agora |
|---|---|---|
| 1 script de 1 MB | 7 MB | 7 MB |
| 1 script de 100 MB | 305 MB | 205 MB |
| 10 de 50 MB, clientes lentos | 626 MB | cerca de 470 MB |
| 40 de 60 MB, clientes lentos | 2344 MB | cerca de 950 MB |
| 60 de 100 MB, clientes lentos | 2543 MB, e nenhum acabou em 5 s | 1243 MB, e 12 acabaram |

Porque é mais do que 256 MB? Os scripts em espera guardam o que já tinham, o mais
antigo pode chegar aos 128 MB, e uma `std::string` que cresce tem por um momento a
versão antiga e a nova. O que interessa é que o crescimento abranda: com 50 vezes
mais scripts não gastamos 50 vezes mais.

**O que não está nesta conta:** o corpo dos pedidos. Esse é limitado por
`client_max_body_size`, que é escolhido por ti: 250 clientes com 1 MB são 250 MB.

**Quando é libertada?** `stop()` esvazia `_output`, e `sendSome()` esvazia `_buffer`
depois do último byte. Se o cliente desligar, o destrutor faz o mesmo.

### Porque escolhemos isto

| Opção | Memória | Preço |
|---|---|---|
| guardar tudo, com dois limites | até cerca de 1,2 GB no pior teste | cerca de dez linhas |
| limitar o número de scripts | depende de cada script | é preciso recusar pedidos pequenos ou criar uma fila |
| enviar aos poucos (*streaming*) | 6 MB | cerca de 250 linhas na primeira versão do projeto: chunked, pausas, mais estados, e um script que falhe a meio já respondeu 200 |

A terceira é a melhor para um servidor a sério. A primeira é a que consegues
explicar inteira.

> **Na defesa:** "Troquei memória por simplicidade, e pus um teto nessa troca."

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
| escreve sem parar | passa dos 128 MB: 502 |
| muitos scripts com muita saída | os mais novos esperam pela sua vez de ser lidos |
| o cliente desliga | `delete client` → `~CgiProcess()` → `stop()` |

### E se o cliente desligar a meio?

Depende de como desliga:

| O cliente | O `poll()` diz | O que fazemos |
|---|---|---|
| parte a ligação (*reset*) | `POLLERR` ou `POLLHUP` | `markClosed()`; o destrutor mata o script |
| fecha normalmente | nada, porque não pedimos `POLLIN` durante o CGI | o script acaba, no máximo aos 5 s; enviamos a resposta e só então damos pelo fecho |

Podíamos pedir `POLLIN` e fechar quando `recv()` desse 0. Mas um cliente pode fechar
só o lado do envio e ficar à espera da resposta. É o que faz
`printf '...' | nc`, e ficava sem ela. Preferimos gastar até 5 segundos de um script.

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
