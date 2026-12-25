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

Por omissão, `recv()` num socket sem dados fica à espera, e o programa inteiro
fica parado com ele. Com um só processo, um cliente calado bloquearia todos.

`setNonBlocking()` liga `O_NONBLOCK`. A partir daí, a chamada volta logo: com
bytes, ou com `-1`.

Falta saber **quando** vale a pena tentar.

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
	waitForEvents();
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
| pipe do script | `POLLIN` | enquanto o script correr |

O enunciado pede que o `poll()` vigie leitura e escrita ao mesmo tempo. É o que
acontece: há uma só chamada, e a mesma lista tem entradas com `POLLIN` e com
`POLLOUT`. Um cliente pode até ter as duas, enquanto espera pelo
`100 Continue`.

Não pedimos `POLLOUT` sem ter nada para enviar: um socket livre está quase sempre
pronto para escrever, e o `poll()` nunca adormecia.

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

Faz-se **um** `recv()` ou **um** `send()` por evento. Um cliente com um ficheiro
de 1 GB avança 64 KB e dá a vez aos outros.

## Porque chega um processo

Servir um cliente é quase só esperar: pela rede, pelo utilizador, pelo script.
Enquanto um espera, o processo trata de outro. Com 250 clientes não há 250
threads, há 250 objetos `Client`, e cada um lembra-se de onde ficou.

## Tempos-limite

O enunciado diz que um pedido nunca pode ficar pendurado. Cada cliente tem um
`_deadline`, verificado por `checkTimeouts()` em cada volta. O `poll()` acorda
pelo menos uma vez por segundo (`POLL_TIMEOUT_MS`) para isso.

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
