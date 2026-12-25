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
