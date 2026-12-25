# Sockets e poll

## Descritores

Um **descritor de ficheiro** é um número inteiro que representa algo aberto pelo
processo: um ficheiro, um pipe, um socket. O 0, o 1 e o 2 já existem (entrada,
saída e erros). `open()`, `pipe()`, `socket()` e `accept()` dão o número livre
mais baixo; `close()` devolve-o.

Um **socket** é um descritor ligado à rede. Escreves nele e os bytes saem no
outro computador.

## Do nada até ao primeiro cliente

`openListeningSocket()`, em `srcs/network/Socket.cpp`:

| Chamada | O que faz |
|---|---|
| `getaddrinfo()` | traduz `"127.0.0.1"` e `"8080"` para a estrutura que o sistema usa |
| `socket()` | cria o socket; ainda não tem endereço |
| `setsockopt(SO_REUSEADDR)` | permite reiniciar logo, sem esperar que ligações antigas expirem |
| `bind()` | associa o socket a um endereço e a uma porta; falha se já estiver ocupado |
| `listen()` | passa a receber ligações e cria a fila de espera |

`Server::acceptClient()` chama `accept()`, que tira um cliente da fila e devolve
**um socket novo**, só para ele. O socket de escuta continua a escutar.

> Confusão habitual: o socket de escuta nunca transporta pedidos nem respostas.

## Bloqueante e não bloqueante

**O problema.** Por omissão, `recv()` num socket sem dados fica à espera, e o
programa inteiro fica parado com ele. Com um só processo, um cliente calado
bloquearia todos.

**A ideia.** Cada descritor tem opções, e `fcntl()` muda-as. Usamos duas:

| Função nossa | Chamada | Efeito |
|---|---|---|
| `setNonBlocking(fd)` | `fcntl(fd, F_SETFL, O_NONBLOCK)` | a operação volta logo: com bytes, ou com `-1` |
| `setCloseOnExec(fd)` | `fcntl(fd, F_SETFD, FD_CLOEXEC)` | o descritor fecha-se sozinho num `execve()` |

São as únicas opções que o enunciado permite. `F_SETFD` não aparece no texto, mas é
o único comando que aceita `FD_CLOEXEC`.

**Quem recebe o quê?**

| Descritor | não bloqueante | fecha no `execve()` |
|---|---|---|
| socket de escuta | sim | sim |
| socket de um cliente | sim | sim |
| pontas do pipe do nosso lado | sim | sim |
| pontas do pipe do lado do script | não, o script conta com um `stdout` normal | sim |
| ficheiro a enviar | não, um disco não faz esperar | sim |

### E se o fcntl() falhar?

É raro, mas um socket que continue bloqueante pode parar o servidor inteiro, e
ninguém ia perceber porquê. Por isso as duas funções devolvem `bool`, e cada sítio
decide o que perde:

| Onde | O que acontece | Quem fecha o descritor |
|---|---|---|
| `openListeningSocket()` | o servidor não arranca e diz porquê | a própria função, antes do `throw` |
| `Server::acceptClient()` | esse cliente é recusado | o `catch` da própria função |
| `CgiProcess::openPipes()` | 500 | `CgiProcess::stop()`, chamado por `sendError()` |
| `ResponseSender::openFile()` | 500 | `closeFile()`, no ficheiro seguinte ou no destrutor |

Nos dois últimos, o número já está guardado no objeto **antes** de o
configurarmos. Assim há sempre um dono, mesmo que a linha seguinte falhe.

> **Na defesa:** "Se não consigo pôr o socket em modo não bloqueante, prefiro perder
> esse cliente a arriscar que ele bloqueie todos os outros."

Falta saber **quando** vale a pena tentar ler.

## poll()

```c
int poll(struct pollfd *fds, nfds_t quantidade, int milissegundos);
```

Cada `struct pollfd` tem três campos:

| Campo | Quem escreve | Significado |
|---|---|---|
| `fd` | nós | o descritor |
| `events` | nós | o que nos interessa |
| `revents` | o sistema | o que aconteceu |

`poll()` adormece até haver novidades ou passar o tempo. Não gasta CPU enquanto
dorme.

| Bandeira | Quer dizer |
|---|---|
| `POLLIN` | há bytes para ler, ou alguém para aceitar, ou o fim da ligação |
| `POLLOUT` | há espaço para escrever |
| `POLLHUP` | o outro lado desligou; vem mesmo sem a pedirmos |
| `POLLERR` | erro; vem mesmo sem a pedirmos |

São bits: `POLLIN | POLLOUT` junta duas, `revents & POLLIN` testa uma.

### No nosso código

```cpp
while (!g_stopRequested)
{
	buildPollList();
	if (waitForEvents())
		dispatchEvents();
	checkTimeouts();
	deleteClosedClients();
}
```

O que cada descritor pede:

| Descritor | Eventos | Quando |
|---|---|---|
| socket de escuta | `POLLIN` | se couber mais um cliente (`canAccept()`) |
| socket do cliente | `POLLIN` | em `READING_REQUEST` ou `WAITING_FOR_HANGUP` |
| socket do cliente | `POLLOUT` | se houver bytes por enviar |
| pipe para o script | `POLLOUT` | enquanto houver corpo para entregar |
| pipe do script | `POLLIN` | enquanto o script correr, se houver memória (ver [05](05-CGI.md)) |

O enunciado pede que o `poll()` vigie leitura e escrita ao mesmo tempo. É o que
acontece: há uma só chamada, e a mesma lista tem entradas com `POLLIN` e com
`POLLOUT`. Um cliente pode até ter as duas, enquanto espera pelo
`100 Continue`.

Não pedimos `POLLOUT` sem ter nada para enviar: um socket livre está quase sempre
pronto para escrever, e o `poll()` nunca adormecia.

### O que devolve o poll()?

**O problema.** `revents` só diz a verdade se o `poll()` tiver corrido bem. Agir
sem olhar para o resultado é ler um teste que não chegou a ser corrigido.

```cpp
const int readyCount = poll(&_pollList[0], _pollList.size(), POLL_TIMEOUT_MS);

if (readyCount == -1 && errno != EINTR)
	recoverFromPollError();
return readyCount > 0;
```

| Devolve | Quer dizer | O que fazemos |
|---|---|---|
| mais de 0 | há tantos descritores com novidades | `dispatchEvents()` |
| 0 | passou 1 segundo sem novidades | só `checkTimeouts()` |
| -1 com `EINTR` | um sinal interrompeu a espera | nada; o `while` volta a ver `g_stopRequested` |
| -1 com outro erro | falhou mesmo | fecha todos os clientes; sem clientes, termina |

**Porque interrompe um sinal o `poll()`?** O sistema tem de o acordar para correr
`requestStop()`. É por isso que o Ctrl-C funciona logo, em vez de esperar 1 segundo.

**Porque fechar todos os clientes?** O erro real mais fácil de provocar é `EINVAL`:
a lista tem mais entradas do que o limite de descritores. Antes de verificarmos o
resultado, medimos o que acontecia: 64 % de CPU e ninguém era atendido. Ao fechar
os clientes, a lista encolhe e a volta seguinte funciona.

**A lista pode estar vazia?** Não. Cada `server` precisa de pelo menos um `listen`,
por isso `&_pollList[0]` existe sempre.

As causas reais são duas, esta e falta de memória no sistema, e as duas melhoram com
uma lista mais curta. Sem clientes para fechar, já não há o que tentar: o programa
termina com uma mensagem.

**Podemos usar `errno` aqui?** Sim. O enunciado proíbe-o depois de *ler ou
escrever*. O `poll()` não faz nenhuma das duas.

## Leituras parciais

O TCP entrega uma sequência de bytes, não mensagens. Um pedido de 100 bytes pode
chegar em 1, 2 ou 100 pedaços, e um `recv()` pode trazer pedido e meio.

Por isso `Client::receiveBytes()` só acrescenta a `_input`, e o parser responde
"ainda não" (`false`) até ter tudo.

`recv()` devolve:

- **> 0**: chegaram esses bytes;
- **0**: o cliente desligou;
- **< 0**: a ligação avariou.

Nos dois últimos casos, `markClosed()`. O enunciado proíbe consultar `errno`
depois de ler ou escrever, e aqui não faz falta: o `poll()` já tinha dito que
havia algo para ler.

## Escritas parciais

`send()` copia bytes para um espaço do sistema. Se ele encher, copia só uma parte
e devolve quantos. `ResponseSender::sendSome()` guarda essa posição em
`_bytesSent` e continua no próximo `POLLOUT`.

**Porque vão os cabeçalhos e o ficheiro no mesmo `send()`?** O TCP não gosta de
enviar dois pacotes pequenos seguidos: guarda o segundo até o primeiro ser
confirmado, e o outro lado pode demorar 40 ms a confirmar. Com dois `send()`, cada
ficheiro pequeno demorava 39 ms; com um, 0,1 ms. Por isso `addResponse()` já junta
os primeiros 64 KB aos cabeçalhos.

Faz-se **um** `recv()` ou **um** `send()` por evento. Um cliente com um ficheiro
de 1 GB avança 64 KB e dá a vez aos outros.

## Porque chega um processo

Servir um cliente é quase só esperar: pela rede, pelo utilizador, pelo script.
Enquanto um espera, o processo trata de outro. Com 250 clientes não há 250
threads, há 250 objetos `Client`, e cada um lembra-se de onde ficou.

## O que devolve cada chamada

| Chamada | Correu mal | O que fazemos |
|---|---|---|
| `socket()`, `setsockopt()`, `bind()`, `listen()` | -1 | mensagem com `strerror(errno)` e exit 1 |
| `accept()` | -1 | não aceita ninguém durante 1 segundo |
| `fcntl()` | -1 | ver a tabela lá em cima |
| `recv()` | 0 desligou, -1 avariou | `markClosed()` |
| `send()` | 0 ou -1 | `markClosed()` |
| `open()` | -1 | 500 |
| `write()` num upload | menos do que pedimos | disco cheio: apaga o ficheiro e responde 500 |
| `pipe()`, `fork()` | -1 | 500, e `stop()` fecha o que já estava aberto |
| `read()` do script | 0 acabou, -1 avariou | trata a resposta; 502 |
| `write()` para o script | -1 | o script fechou o `stdin`: deixamos de escrever e lemos a resposta |
| `dup2()`, `chdir()`, `execve()` no filho | -1 | o filho sai e o cliente recebe 502 |
| `shutdown()`, `close()` | -1 | nada: já estávamos a acabar com ele. Num upload, sim: apaga o ficheiro e responde 500 |

### O que o sistema permite, o que o enunciado permite, o que fazemos

| Assunto | O sistema permite | O enunciado diz | Nós |
|---|---|---|---|
| tentar `recv()` sem `poll()` | sim, dá -1 | nota 0 | sempre depois do `poll()` |
| `errno` depois de `recv()` | sim | proibido | tratamos -1 como avaria |
| `errno` depois de `poll()` ou `bind()` | sim | não proíbe | usamos |
| ficheiros sem `poll()` | sim | permitido | lemos 64 KB de cada vez |
| `clock_gettime()` | sim | não está na lista | usamos `std::time()` |

## Tempos-limite

O enunciado diz que um pedido nunca pode ficar pendurado. Cada cliente tem um
`_deadline`, verificado por `checkTimeouts()` em cada volta. O `poll()` acorda
pelo menos uma vez por segundo (`POLL_TIMEOUT_MS`) para isso.

A conta é `agora + segundos`. Há um só `_deadline` por cliente, porque só um deles
interessa de cada vez: `enterState()` escreve por cima do anterior.

| Constante | Segundos | Recomeça? | Se passar |
|---|---|---|---|
| `HEAD_TIMEOUT` | 10 | não | 408, ou fecha se nada chegou |
| `BODY_TIMEOUT` | 30 | sempre que chegam bytes | 408 |
| `CGI_TIMEOUT` | 5 | não | 504 |
| `SEND_TIMEOUT` | 60 | sempre que saem bytes | fecha |
| `HANGUP_TIMEOUT` | 2 | não | fecha |

O primeiro não recomeça de propósito: senão, um cliente que enviasse um byte de
cabeçalho por segundo ocupava o lugar para sempre (ataque *slowloris*). O de
envio é longo porque o `poll()` só volta a dizer `POLLOUT` quando uma boa parte
do espaço do sistema fica livre, e com uma rede lenta isso demora.

**Que precisão têm?** `std::time()` conta segundos inteiros e o `poll()` pode
dormir 1 segundo. Um limite de 5 segundos chega entre os 4 e os 6. Para isto serve.

**E se alguém acertar o relógio do computador?** `std::time()` salta com ele. Para a
frente, os prazos acabam mais cedo; para trás, acabam mais tarde. Um relógio que
só avança (`clock_gettime()` com `CLOCK_MONOTONIC`) resolvia, mas a função não está
na lista do enunciado. É uma limitação que aceitamos.

**Uma ligação keep-alive sem pedidos** está em `READING_REQUEST` com o prazo de 10
segundos. Se nada chegar, fecha sem resposta: não havia pedido a que responder.

## Sinais

- `SIGINT` e `SIGTERM` chamam `requestStop()`, que só muda uma variável global. O
  `poll()` é interrompido, o `while` vê a variável e os destrutores limpam tudo.
- `SIGPIPE` é ignorado. Sem isso, escrever para um socket ou pipe que já ninguém lê
  matava o servidor.

## Experimenta

```sh
strace -f -e trace=poll,accept,recvfrom,sendto ./webserv
```

Faz um `curl` e encontra, para cada `recvfrom` e `sendto`, o `poll` que o
autorizou.

O `strace` também consegue estragar uma chamada, para veres o que acontece. Aqui,
o primeiro `fcntl()` falha:

```sh
strace -e trace=fcntl -e inject=fcntl:error=EPERM:when=1 ./webserv
```

`make stress` faz isto a nove chamadas diferentes, 43 vezes.
