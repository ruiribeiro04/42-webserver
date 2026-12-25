# Soluções dos exercícios

Lê só depois de tentares.

## 1

`acceptClient` → `handleEvents` → `handleSocket` → `receiveBytes` → `parseInput` →
`parseHead` → `acceptHead` → `parseBody` → `handleRequest` → construtor de
`RequestHandler` (`findFile`, `findInterpreter`) → `isCgi` → `handle` →
`serveDirectory` → `makeListingResponse` → `sendResponse` → `addResponse` →
`sendBytes` → `sendSome` → `finishResponse`.

A listagem é criada e o seu tamanho vai no `Content-Length`, mas `withBody` é
`false` e o corpo não é enviado.

## 2

| Pedido | Resposta | Porquê |
|---|---|---|
| `/files` | 301 para `/files/` | é uma pasta e falta a barra |
| `/files2` | 404 | não pertence a `/files`; `www/files2` não existe |
| `%2e%2e` | 400 | descodificado, é `..` |
| `DELETE /index.html` | 405 | a `location /` só permite `GET HEAD` |
| `POST /files/` | 405 | idem |
| sem `Host` | 400 | obrigatório em HTTP/1.1 |

## 3

Nos sockets de escuta. `dispatchEvents()` decide com `i < _listeners.size()`, por
isso depende de virem primeiro. Se a ordem mudasse, `updateClient(*NULL)` era
comportamento indefinido: provavelmente um *segmentation fault*.

## 4

É do `RequestParser`, dentro do `Client`, e o `RequestHandler` só vive durante
`handleRequest()`. Exemplo de erro: guardar o `RequestHandler` num membro de
`Client` e usá-lo depois de `_parser.reset()`. O endereço ainda existia, mas o
conteúdo já não. Pior: construí-lo com `Request()`, um temporário destruído no fim
da linha.

## 5

| Objeto | Nasce | Morre |
|---|---|---|
| `Server` | em `main()` | no fim do `try` |
| `Client` | `new` em `acceptClient()` | `delete` em `deleteClosedClients()` ou `~Server()` |
| `Response` em `readCgi()` | devolvida por `parseCgiOutput()` | no fim da função; `_sender` já copiou o conteúdo |
| `CgiProcess` | com o `Client`, sem processo nenhum | com o `Client`; o processo vive entre `start()` e `stop()` |
| `HttpError` | no `throw` | no fim do `catch` |

## 6

Depois do `sendto` parcial vem sempre um `poll`. Continua-se dali no próximo
`POLLOUT`. Chamar `sendto` outra vez seria escrever sem o `poll()` ter autorizado.

## 7

Uma linha, em `Response::statusLineAndHeaders()`:

```cpp
text << "X-Powered-By: 42\r\n";
```

Todas as respostas passam por essa função, incluindo as páginas de erro e o CGI.
A exceção é o `100 Continue`, que não é uma resposta final.

## 8

`HEAD_TIMEOUT = 3` em `srcs/network/Client.cpp`. Quem não envia nada é desligado
sem resposta; quem enviou meio cabeçalho recebe 408. A diferença está em
`requestStarted`, em `checkTimeout()`.

## 9

`includes/config/ServerConfig.hpp`, em `Location`:

```cpp
int cgiTimeout;
```

`srcs/config/ServerConfig.cpp`, na lista de inicialização, pela ordem da
declaração:

```cpp
cgiTimeout(5)
```

`srcs/config/ConfigSettings.cpp`:

```cpp
static int parseSeconds(const Directive &directive)
{
	unsigned long seconds = 0;

	requireCount(directive, 1);
	if (!parseNumber(directive.values[0], 10, seconds) || seconds == 0 || seconds > 3600)
		throw std::runtime_error("'" + directive.name + "' needs 1 to 3600 seconds");
	return static_cast<int>(seconds);
}
```

e em `applySetting()`:

```cpp
else if (name == "cgi_timeout")
	location.cgiTimeout = parseSeconds(directive);
```

`srcs/network/Client.cpp`, em `startCgi()`:

```cpp
enterState(RUNNING_CGI, location().cgiTimeout);
```

A herança do `server` não precisa de código: a `location` começa como uma cópia.

## 10

1. `isImplementedMethod()`: acrescentar `|| method == "OPTIONS"`.
2. `RequestHandler::isCgi()`: excluir também `OPTIONS`.
3. Separar de `refuseMethod()` uma função `allowedMethods()`, que devolve a lista.
4. Em `handle()`, a seguir ao 405:

```cpp
if (_request.method == "OPTIONS")
	return describeMethods();
```

```cpp
Response RequestHandler::describeMethods() const
{
	Response response(204);

	response.addHeader("Allow", allowedMethods());
	return response;
}
```

O 405 continua a funcionar para as `location` que não tenham `OPTIONS` em
`allow_methods`.

## 11

Em `filesOfForm()`, depois de `parseMultipart()`:

```cpp
if (files.size() > MAX_FILES)
	throw HttpError(413);
```

413 (*Content Too Large*) é o mais próximo. 400 também se defende. O importante é
verificar **antes** de guardar o primeiro ficheiro.

## 12

| Causa | Como confirmar |
|---|---|
| o `cgi_path` não existe nesta máquina | `ls -l` do caminho |
| o script não escreve a linha vazia depois dos cabeçalhos | corre-o com `\| cat -A` |
| rebenta por falta de uma variável de ambiente | o erro aparece no terminal do servidor |
| usa um caminho relativo a outra pasta | corre-o a partir da pasta do script |

## 13

Depois do `fork()`, **cada** processo tem os quatro descritores. Quando o script
começa: o filho tem só 0, 1 e 2, porque `dup2()` copiou os dois que interessam e
`FD_CLOEXEC` fechou os originais. O pai tem `_inputFd` e `_outputFd`.

## 14

| | O que muda |
|---|---|
| a | `read()` nunca devolve 0, porque o pai ainda tem a ponta de escrita. Todos os CGI dão 504 |
| b | quase sempre nada, e é isso que o torna perigoso: só se nota se o outro lado fechar entre o `poll()` e a escrita. Nesse instante, `SIGPIPE` mata o servidor. Consegues provocá-lo com `kill -STOP` no servidor enquanto o script lê 64 KB e fecha o `stdin` |
| c | com dois pedidos no mesmo envio, o segundo só tem resposta ao fim de 10 s, e é um 408 |
| d | `/../Makefile` passa a ser servido: qualquer ficheiro do disco fica acessível |
| e | um cliente que se liga e ainda não enviou nada é desligado logo: o socket está pronto para escrever, `send()` de 0 bytes devolve 0 e isso conta como erro |
| f | quase nada: apagar uma pasta passa de 409 para 403, porque `isRegularFile()` ainda a recusa. É uma verificação que existe só para dar o código certo |

## 15

a) 304. b) 304: é uma lista, e o `W/` não conta. c) 304: o ficheiro existe. d) 404: o
`stat()` vem antes da etiqueta. e) 200: as aspas fazem parte da etiqueta. f) 200: a
etiqueta tem de ser igual, não basta contê-la.

## 16

| | Quem fecha |
|---|---|
| a | `openListeningSocket()` fecha o socket e lança; `main()` apanha e `~Server()` fecha os que já estavam abertos |
| b | os quatro números já são membros de `CgiProcess`: `sendError()` chama `stop()`, que os fecha |
| c | igual ao anterior; `_pid` é -1, por isso `stop()` não chama `kill()` |
| d | o `catch` de `acceptClient()`; o `Client` não chegou a existir, logo não há destrutor |

## 17

a) As somas são 90, 190, 260 e 265 MB. Lemos os dois primeiros.
b) Ficam 100, 170 e 175 MB. Lemos os três.
c) As somas são 5, 75, 175 e 265 MB: só o último espera. A ordem importa, porque cada
um conta com os que chegaram antes.

## 18

a) `serveFile()` → `handle()` → `handleRequest()` → `parseInput()` →
`receiveBytes()` → `handleSocket()` → apanhada em `Client::handleEvents()`.
b) `loadFileChunk()` → `sendSome()` → `sendBytes()` → `handleSocket()` →
`Client::handleEvents()`, que só apanha `HttpError` → apanhada em
`Server::updateClient()`. A resposta já ia a meio, por isso só resta fechar.
c) `openListeningSocket()` → `addListeningSocket()` → `openListeningSockets()` →
apanhada em `main()`.

## 19

`/kapouet/readme.txt` abre `readme.txt` dentro do `root` dessa location, sem a
palavra `kapouet`. O link mostra o conteúdo de `/etc/hostname`: `stat()` e `open()`
seguem-no. O `DELETE` apaga só o link.

## 20

Com um só `listen`, o socket de escuta usa os dois primeiros (`O_NONBLOCK` e
`FD_CLOEXEC`). O terceiro é o `O_NONBLOCK` do primeiro cliente: a ligação cai sem
resposta e aparece `client refused: cannot configure the socket`. O segundo cliente
é atendido normalmente.

## 21

```cpp
TEST(handler, head_with_a_star_is_304)
{
	TempDir directory;
	Request request = makeRequest("HEAD", "/a.txt");

	directory.addFile("a.txt", "hello");
	request.headers["if-none-match"] = "*";
	CHECK_EQ(handle(directory, request, "").status, 304);
}
```

Para o ver falhar, troca 304 por 200, ou tira o `if (condition == "*")` de
`matchesETag()`.

## 22

Recomeçar o prazo de um cliente em `RUNNING_CGI` sempre que não o lemos. O problema:
quem está à frente pode estar a receber muito devagar, com o prazo a recomeçar a
cada envio. Os outros esperavam sem fim, e o enunciado diz que um pedido nunca pode
ficar pendurado. Um 504 é uma resposta.
