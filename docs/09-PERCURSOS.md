# Percursos

Dezanove situações, seguidas função a função. Tapa os passos com a mão e tenta prever
o seguinte.

Abreviaturas: **S** = `srcs/network/Server.cpp`, **C** = `srcs/network/Client.cpp`,
**RS** = `srcs/network/ResponseSender.cpp`, **RP** = `srcs/http/RequestParser.cpp`,
**BR** = `srcs/http/BodyReader.cpp`, **RH** = `srcs/http/RequestHandler.cpp`,
**CP** = `srcs/cgi/CgiProcess.cpp`.

## 1. GET /index.html

| Passo | Função | Estado e dados |
|---|---|---|
| 1 | S `acceptClient()` | `accept()` dá um descritor novo; `new Client`; `READING_REQUEST`, 10 s |
| 2 | S `buildPollList()` | `wantedEvents()` devolve `POLLIN` |
| 3 | C `receiveBytes()` | um `recv()`; `_input` tem o pedido |
| 4 | C `parseInput()` → RP `parseHead()` | `_request` preenchido; `_input` vazio |
| 5 | C `acceptHead()` | `findLocation()` escolhe `/`; limite do corpo |
| 6 | BR `read()` | 0 bytes esperados: completo |
| 7 | C `handleRequest()` → RH | `_filePath` = `www/index.html`; `isCgi()` é falso |
| 8 | RH `serveFile()` | `stat()`; `Response` 200 com `filePath` |
| 9 | C `sendResponse()` → RS `addResponse()` | `open()`; em `_buffer`, os cabeçalhos e os primeiros 64 KB do ficheiro; `SENDING_RESPONSE`, 60 s |
| 10 | RS `loadFileChunk()` | o ficheiro coube todo: `closeFile()` |
| 11 | S `buildPollList()` | agora `wantedEvents()` devolve `POLLOUT` |
| 12 | RS `sendSome()` | um `send()` leva tudo; `_buffer` fica vazio |
| 13 | C `finishResponse()` | keep-alive: `prepareNextRequest()`, de novo `READING_REQUEST` |

O socket é do `Client`. O ficheiro é do `ResponseSender` e fecha no fim da
leitura.

## 2. GET /missing.html

Igual até ao passo 7. Depois:

1. RH `serveFile()`: `stat()` falha → `throw HttpError(404)`.
2. A exceção sai de `handle()`, `handleRequest()`, `parseInput()`,
   `receiveBytes()` e `handleSocket()`.
3. C `handleEvents()` apanha-a → `sendError(404)`.
4. `makeErrorResponse()` encontra `error_page 404` e devolve uma `Response` 404
   com `filePath` = `www/errors/404.html`.
5. `sendResponse()`, como no percurso 1.

`_keepAlive` já era `true` (foi definido antes de `handle()`): a ligação continua.

## 3. POST com corpo

`POST /uploads/a.txt`, `Content-Length: 5`, corpo `hello`.

1. RP `prepareBody()`: lê 5 → `BodyReader::expectLength(5)`.
2. C `acceptHead()` → `applyBodyLimit()`: 5 cabe nos 10 MB. Senão, 413 já aqui.
3. BR `readPlainData()`: `moveData()` passa 5 bytes de `_input` para
   `_request.body`; `_remaining` chega a 0; `COMPLETE`.
4. RH `handle()` → `storeUpload()` em `srcs/http/Upload.cpp`.
5. `fileOfPlainBody()`: nome `a.txt`, tirado do URL.
6. `saveFile()`: valida o nome, recusa se existir (409), cria-o com `open()` e
   `O_CREAT | O_EXCL`, e escreve com um `write()`.
7. `Response` 201 com `stored:\n- a.txt`.

## 4. Upload por formulário

Igual ao 3, com `Content-Type: multipart/form-data; boundary=XyZ`.

1. `storeUpload()` vê o tipo e chama `filesOfForm()`.
2. `parseMultipart()`: `findParameter()` tira o `boundary`; o ciclo corta o corpo;
   `parsePart()` separa cabeçalhos e conteúdo.
3. As partes sem `filename` são ignoradas. Se não sobrar nenhuma, 400.
4. `filesOfForm()` corta o nome depois da última `/` ou `\`.
5. `saveFile()` para cada uma; 201 com a lista.

Um corpo malformado dá 400. O servidor continua.

## 5. DELETE /uploads/a.txt

1. A `location /uploads` permite `DELETE`. Numa sem
   `DELETE` seria 405, em `refuseMethod()`.
2. RH `findFile()`: num `DELETE`, uma pasta nunca é trocada pelo seu índice.
3. RH `deleteFile()`: não existe → 404; é uma pasta → 409; `std::remove()` falha →
   403.
4. `Response(204)`: sem corpo nem `Content-Length` (`allowsBody()`).

## 6. GET /cgi-bin/hello.py

| Passo | Função | O que muda |
|---|---|---|
| 1 | C `handleRequest()` | `isCgi()`: a extensão `.py` está em `cgiInterpreters` |
| 2 | C `startCgi()` | o ficheiro existe; `buildCgiEnvironment()` |
| 3 | CP `start()` | 2 pipes configurados, `fork()`, `execve()` no filho; `RUNNING_CGI`, 5 s |
| 4 | S `watchClient()` | mais duas entradas; o socket fica com `events` = 0 |
| 5 | C `feedCgi()` → CP `writeInput()` | corpo vazio: fecha logo; o script vê o fim |
| 6 | C `readCgi()` → CP `readOutput()` | `_output` cresce, um `read()` por evento |
| 7 | CP `readOutput()` | `read()` devolve 0: acabou |
| 8 | `parseCgiOutput()` | texto → `Response` |
| 9 | CP `stop()` | fecha, `kill()`, `waitpid()` |
| 10 | C `sendResponse()` | `SENDING_RESPONSE` |

## 7. Pedido em vários recv()

`GET / HTTP/1.1\r\nHo` chega primeiro, `st: a\r\n\r\n` depois.

1. `recv()` n.º 1: `_input` = `GET / HTTP/1.1\r\nHo`.
2. RP `parseHead()` não encontra `\r\n\r\n` → `false`. Não retira nada.
3. `parseInput()` volta. Estado: `READING_REQUEST`. Os 10 s **não** recomeçam.
4. O `poll()` trata dos outros clientes.
5. `recv()` n.º 2: `_input` tem o cabeçalho completo → continua como no 1.

Num corpo, quem se lembra de onde ficou é o `BodyReader` (`_state`,
`_remaining`), e aí o tempo recomeça a cada pedaço.

## 8. Resposta em vários send()

1. `_buffer` tem 200 000 bytes. `send()` devolve 80 000.
2. `_bytesSent` = 80 000. `hasPendingData()` é verdade: `wantedEvents()` continua a
   pedir `POLLOUT`.
3. Quando o cliente ler, o `poll()` avisa. `start` aponta para
   `_buffer.data() + 80000`.
4. Quando `_bytesSent == _buffer.size()`: esvazia e, se houver ficheiro, carrega
   mais 64 KB.
5. Sem nada pendente: `finishResponse()`.

Se o cliente nunca ler, ao fim de 60 s sem progresso `checkTimeout()` fecha-o.

## 9. Cliente que desaparece

| Quando | O que o `poll()` diz | O que acontece |
|---|---|---|
| a enviar o pedido | `POLLIN` | `recv()` devolve 0 → `markClosed()` |
| a receber a resposta | `POLLOUT`, `POLLHUP` ou `POLLERR` | `send()` falha, ou fecha logo |
| durante o CGI | `POLLHUP` ou `POLLERR` se a ligação se partiu | `markClosed()` |

No fim da volta: `deleteClosedClients()` → `delete` → `~Client()` fecha o socket,
`~ResponseSender()` o ficheiro, `~CgiProcess()` mata e recolhe o script.

> Se durante o CGI o cliente só fechar o seu lado de envio, o servidor não dá por
> isso até tentar responder. O script tem no máximo 5 s.

## 10. CGI que não acaba

`GET /cgi-bin/loop.py`

1. Percurso 6 até ao passo 5. `_deadline` = agora + 5.
2. Nada chega pelo pipe. O `poll()` acorda a cada segundo, no máximo.
3. S `checkTimeouts()` → C `checkTimeout()`: passou o prazo em `RUNNING_CGI`.
4. `sendError(504)`: `_cgi.stop()` mata e recolhe; página de erro.

Os outros clientes não notam: nada bloqueou.

## 11. Dois clientes ao mesmo tempo

A pede um ficheiro de 50 MB. B pede `/index.html`.

| Volta | Lista do `poll()` | O que se faz |
|---|---|---|
| 1 | escuta, A(`POLLOUT`) | A: 64 KB |
| 2 | escuta **pronto**, A(`POLLOUT`) | aceita B; A: 64 KB |
| 3 | escuta, A(`POLLOUT`), B(`POLLIN`) | A: 64 KB; B: lê e prepara a resposta |
| 4 | escuta, A(`POLLOUT`), B(`POLLOUT`) | A: 64 KB; B: cabeçalhos e ficheiro, terminou |

B não espera que A acabe. Cada um tem o seu `_input`, `_state` e `_sender`.

## 12. Pedido malformado

`GET / HTTP/1.1` sem `Host`.

1. RP `prepareBody()`: HTTP/1.1 sem `Host` → `throw HttpError(400)`.
2. C `handleEvents()` → `sendError(400)`. `path` já é `/`, por isso a página de
   erro respeita a `location`.
3. `_keepAlive` ainda é `false`: a resposta leva `Connection: close`.
4. Depois de enviada: `shutdown(SHUT_WR)` e `WAITING_FOR_HANGUP`.
5. O cliente desliga (`recv()` devolve 0), ou passam 2 s → fechado.

## 13. GET condicional que dá 304

`GET /style.css` com `If-None-Match: "248-17"`. Igual ao 1 até ao passo 7. Depois:

| Passo | Função | Dados e donos |
|---|---|---|
| 1 | RH `serveFile()` | `stat()`: o ficheiro existe, tem 248 bytes e data 17 |
| 2 | RH `matchesETag()` | a etiqueta está no cabeçalho: `true` |
| 3 | RH `serveFile()` | `Response(304)` com `ETag` e `Last-Modified`; **não** chama `setFile()` |
| 4 | C `sendResponse()` → RS `addResponse()` | `fileSize` é 0: nada é aberto |
| 5 | `Response::statusLineAndHeaders()` | `allowsBody()` é falso: sem `Content-Length` |
| 6 | C `finishResponse()` | keep-alive: volta a `READING_REQUEST` |

Nenhum descritor foi aberto além do socket.

## 14. Acesso recusado a um ficheiro

`GET /segredo.txt`, com `chmod 000`.

1. RH `findFile()`: caminho `www/segredo.txt`.
2. RH `serveFile()`: `stat()` funciona, porque só precisa de permissão na pasta. É um
   ficheiro normal.
3. `access(..., R_OK)` falha → `throw HttpError(403)`.
4. C `handleEvents()` → `sendError(403)` → página de erro.

O ficheiro nunca foi aberto: não há nada para fechar. Estado: `SENDING_RESPONSE`. Um
FIFO seguia o mesmo caminho, mas parava no `S_ISREG()`.

## 15. CGI que escreve demais

Um script escreve sem parar.

1. Percurso 6 até ao passo 6. `_output` cresce 64 KB de cada vez.
2. CP `readOutput()`: `_output` tem 128 MB, chegam mais bytes.
   `_output.size() + received > MAX_OUTPUT_SIZE` → `throw HttpError(502)`. Os novos
   não são guardados.
3. C `handleEvents()` apanha → `sendError(502)`.
4. CP `stop()`: fecha os pipes, mata, recolhe, e `swap()` devolve os 128 MB.
5. `sendResponse()` com a página de erro.

Se a saída fosse de 128 MB certos, o `read()` seguinte dava 0 e a resposta era
normal.

## 16. Memória comum cheia

A e B têm 100 MB cada, já em `SENDING_RESPONSE`, com leitores lentos. C está em
`RUNNING_CGI` com 80 MB lidos. D também, com 30 MB.

1. S `buildPollList()`: as somas são 100, 200, 280 e 310 MB. C e D não são lidos.
2. Os pipes de saída de C e D não entram na lista; os de entrada entram. O script de C
   enche o pipe e para no `print()`.
3. A recebe tudo: RS `sendSome()` esvazia `_buffer`.
4. Volta seguinte: 0, 100, 180, 210 MB. C e D voltam a ser lidos.
5. Se A demorasse mais de 5 s: C `checkTimeout()` → 504 para os clientes C e D.

Ninguém marcou C como "parado": a decisão é tomada de novo em cada volta. Um cliente E
que peça um script pequeno é atendido no meio disto tudo: tem menos de 1 MB.

## 17. Cliente que desaparece durante um CGI

| Passo | Ligação partida (*reset*) | Fecho normal |
|---|---|---|
| 1 | `poll()` marca `POLLERR` ou `POLLHUP`, mesmo sem os pedirmos | nada: não pedimos `POLLIN` |
| 2 | C `handleSocket()` → `markClosed()` | o script continua, até 5 s |
| 3 | S `deleteClosedClients()` → `delete` | C `readCgi()` → `sendResponse()` |
| 4 | `~CgiProcess()` → `stop()`: mata e recolhe | RS `sendSome()`: uma resposta pequena sai sem erro; o fecho aparece no `recv()` ou no `send()` seguinte → `markClosed()` |
| 5 | `~Client()` fecha o socket | igual |

Nos dois casos, o dono do processo é o `CgiProcess` dentro do `Client`. Apagar um
apaga o outro.

## 18. Um socket que não se deixa configurar

| Passo | No arranque | Num cliente |
|---|---|---|
| 1 | `openListeningSocket()`: `socket()` dá 3 | S `acceptClient()`: `accept()` dá 7 |
| 2 | `startListening()`: `setNonBlocking(3)` devolve `false`; não chega ao `bind()` | `setNonBlocking(7)` devolve `false` |
| 3 | guarda o texto do erro, `freeaddrinfo()`, `close(3)` | `throw std::runtime_error` dentro do `try` |
| 4 | `throw`, apanhado em `main()` | o `catch` logo abaixo: mensagem e `close(7)` |
| 5 | `~Server()` fecha os outros sockets; exit 1 | o ciclo continua; os outros não notam |

Em nenhum caso o número é fechado duas vezes: ainda não tinha sido entregue a
nenhum objeto.

## 19. Ctrl-C com um CGI a correr

1. O processo dorme em S `waitForEvents()`.
2. Chega `SIGINT`. O sistema acorda-o e corre `requestStop()`: `g_stopRequested` = 1.
3. `poll()` devolve -1 com `EINTR`. Não é uma avaria: `waitForEvents()` devolve
   `false` e `dispatchEvents()` não corre.
4. `checkTimeouts()` e `deleteClosedClients()` correm como sempre.
5. O `while` vê `g_stopRequested` e sai. Escreve `stopping`.
6. `main()` chega ao fim do `try`: `~Server()` apaga cada `Client`. O `CgiProcess`
   dentro dele mata e recolhe o script.
7. Fecham-se os sockets de escuta. Exit 0.

Se o sinal chegasse logo a seguir ao teste do `while`, o `poll()` dormia no máximo
um segundo, e só depois o servidor saía.
