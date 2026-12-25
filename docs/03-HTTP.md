# HTTP

HTTP é texto com regras de pontuação. As linhas acabam em `\r\n` (CRLF).

## O pedido

```http
POST /upload/a.txt?x=1 HTTP/1.1
Host: 127.0.0.1:8080
Content-Length: 5

hello
```

| Parte | Onde fica | Função |
|---|---|---|
| linha de pedido | `method`, `target`, `version` | `parseRequestLine()` |
| caminho e query | `path`, `query` | `parseTarget()` |
| cabeçalhos | `headers`, nomes em minúsculas | `parseHeaderLine()` |
| linha vazia | fim do cabeçalho | `parseHead()` procura `\r\n\r\n` |
| corpo | `body` | `BodyReader::read()` |

### Do URL ao caminho seguro

`parseTarget()` faz `normalizePath(percentDecode(...))`, por esta ordem:

1. `/a%20b/%2e%2e/x` → descodificar → `/a b/../x`
2. verificar segmentos → há um `..` → 400

Verificar primeiro deixava passar `%2e%2e`. É a defesa contra pedidos como
`/../../etc/passwd`.

### Onde acaba o corpo

O HTTP dá duas formas, e nunca se pode adivinhar:

**Content-Length** diz o número de bytes.

**Transfer-Encoding: chunked** envia blocos com o tamanho em hexadecimal:

```http
POST /uploads/x HTTP/1.1
Host: a
Transfer-Encoding: chunked

5\r\n
hello\r\n
6\r\n
 world\r\n
0\r\n
\r\n
```

`BodyReader` é uma máquina de estados: `CHUNK_SIZE` → `CHUNK_DATA` →
`CHUNK_SIZE` → ... → `CHUNK_TRAILER` → `COMPLETE`. O resultado, `hello world`,
fica igual a um corpo normal. É assim que o CGI o recebe.

O `Host` é um nome com uma porta opcional. Com espaços ou uma `/` está estragado, e
é 400.

Se vierem as duas formas de tamanho, é 400. Dois servidores que discordem sobre o fim
de um pedido podem ser enganados (*request smuggling*).

## A resposta

```http
HTTP/1.1 200 OK
Server: webserv
Date: Fri, 25 Dec 2026 03:35:52 GMT
Connection: keep-alive
Content-Length: 659
ETag: "659-1798169715"
Last-Modified: Fri, 25 Dec 2026 03:35:15 GMT
Content-Type: text/html

<!DOCTYPE html>...
```

Feita por `Response::statusLineAndHeaders()`. O `Content-Length` é obrigatório
com keep-alive: sem ele, o cliente não sabe onde acaba a resposta.

## Métodos

| Método | Faz | Função | Sucesso |
|---|---|---|---|
| `GET` | devolve o recurso | `serveFile()`, `serveDirectory()` | 200 |
| `HEAD` | igual ao GET, sem corpo | a mesma; `sendResponse()` omite o corpo | 200 |
| `POST` | guarda um ficheiro, ou entrega o corpo a um script | `storeUpload()` | 201 |
| `DELETE` | apaga um ficheiro | `deleteFile()` | 204 |

Outro método dá 501 (o servidor não o conhece). Um método conhecido mas proibido
na `location` dá 405, com o cabeçalho `Allow`.

## Códigos de estado

| Código | Quando |
|---|---|
| 200, 201, 204 | correu bem; ficheiro criado; correu bem e não há corpo |
| 301, 302, 303, 307, 308 | redireção |
| 304 | o cliente já tem esta versão |
| 400 | pedido malformado |
| 403 | existe mas não é permitido |
| 404, 405 | não existe; método não permitido |
| 408 | o cliente demorou demasiado |
| 409 | conflito: o ficheiro já existe, ou `DELETE` numa pasta |
| 413, 414, 431 | corpo, URL ou cabeçalhos demasiado grandes |
| 500 | falhou do nosso lado |
| 501, 505 | método ou versão que não suportamos |
| 502, 504 | o script respondeu mal; o script demorou demasiado |

4xx: a culpa é do pedido. 5xx: a culpa é do servidor.

## Escolher o que servir

`RequestHandler::handle()` pergunta, por ordem:

1. A `location` tem `return`? → redireção.
2. O método é permitido? → senão, 405.
3. `POST`? → `storeUpload()`.
4. `DELETE`? → `deleteFile()`.
5. É uma pasta? → `serveDirectory()`.
6. Senão → `serveFile()`.

Antes disso, `Client::handleRequest()` pergunta `isCgi()`.

**Pastas.** `/files` sem barra final é redirecionado para `/files/`. Sem a barra,
um link relativo `a.txt` dentro da página apontaria para `/a.txt`. Com a barra:
ficheiro de índice, se houver; senão listagem, se `autoindex on`; senão 403.

**Ficheiros grandes.** `Response` só leva o **nome**. `ResponseSender` abre-o e
envia 64 KB de cada vez, por isso um ficheiro de 1 GB não ocupa 1 GB.

## Não enviar outra vez o que o cliente já tem

**O problema.** Uma página com vinte imagens é visitada todos os dias. As imagens
não mudaram. Enviá-las de novo é desperdício.

**A ideia.** Pensa num jornal na caixa do correio. Antes de imprimir outro, o
carteiro pergunta: "qual é a data do que tens aí?". Se for o de hoje, não traz nada.
A "data" chama-se `ETag`: uma etiqueta que muda quando o ficheiro muda.

**No nosso projeto.** `serveFile()` cria-a com o tamanho e a data de modificação:
`"248-1798169715"`. À primeira:

```http
GET /style.css HTTP/1.1
Host: a

HTTP/1.1 200 OK
ETag: "248-1798169715"
Content-Length: 248
```

À segunda, o browser mostra a etiqueta que tem:

```http
GET /style.css HTTP/1.1
Host: a
If-None-Match: "248-1798169715"

HTTP/1.1 304 Not Modified
ETag: "248-1798169715"
```

O 304 não tem corpo nem `Content-Length`: acaba na linha vazia.

`matchesETag()` percebe as três formas do cabeçalho:

| `If-None-Match` | O que pergunta | Resposta |
|---|---|---|
| `"248-1798169715"` | "é esta?" | 304 se for igual |
| `"antiga", W/"248-1798169715"` | "é alguma destas?" | 304 se uma for igual |
| `*` | "existe?" | 304 se o ficheiro existir |
| `"outra"` | | 200, com o ficheiro |

O `W/` quer dizer "equivalente, mas talvez não byte a byte". Para poupar um envio,
isso chega, por isso não ligamos ao `W/` (RFC 9110, 13.1.2).

**E se o ficheiro não existir?** 404, mesmo com `*`: o `stat()` vem primeiro.

**Porque basta procurar com `find()`?** As aspas fazem parte da etiqueta, e uma
etiqueta não pode ter aspas lá dentro. Se `"248-1798169715"` aparece no cabeçalho,
com as duas aspas, é uma das etiquetas da lista e não um pedaço de outra.

> **Na defesa:** "O 304 quer dizer: o que tens serve, não te envio nada."

## HEAD

É o GET sem o corpo. Os cabeçalhos são os mesmos, incluindo o `Content-Length` do
ficheiro que *seria* enviado. `sendResponse()` passa `withBody` a `false`.

## Uploads

Um formulário HTML envia `multipart/form-data`:

```http
POST /upload HTTP/1.1
Content-Type: multipart/form-data; boundary=XyZ
Content-Length: 116

--XyZ
Content-Disposition: form-data; name="file"; filename="a.txt"
Content-Type: text/plain

conteúdo
--XyZ--
```

`parseMultipart()` corta o corpo pelo separador. `filesOfForm()` fica só com a
última parte do nome, para `../../x` não sair da pasta. `saveFile()` recusa
substituir um ficheiro (409) e cria-o com `O_CREAT | O_EXCL`: ou é um ficheiro novo,
ou o `open()` falha. Assim, um link simbólico esquecido nessa pasta não leva os
bytes do cliente para outro sítio.

Com vários ficheiros no mesmo formulário, guardamos um de cada vez. Se o segundo
falhar, a resposta é um erro mas o primeiro já lá está.

Um corpo que não seja `multipart` é guardado tal como está, com o nome que vem no
URL, ou `upload_1`, `upload_2`, ... se o URL não tiver nome.

## Keep-alive

Abrir uma ligação TCP custa tempo, por isso o HTTP/1.1 reutiliza-a. No fim da
resposta, `finishResponse()` prepara o pedido seguinte (`prepareNextRequest()`) ou despede-se.

Se o próximo pedido já estiver em `_input`, é tratado logo. O `poll()` não ia
avisar: para ele, esses bytes já foram lidos.

## 100 Continue

Antes de enviar um corpo grande, o `curl` pede licença com
`Expect: 100-continue` e espera. `acceptHead()` primeiro verifica o tamanho (413)
e só depois responde `100 Continue`. O upload recusado nem chega a sair.

## Erros

`throw HttpError(404)` → `Client::handleEvents()` → `sendError()` →
`makeErrorResponse()`: a página de `error_page`, se existir, ou uma embutida.

Se o erro aconteceu antes de o pedido estar completo, a ligação fecha: o resto
desse pedido pode ainda vir a caminho e seria confundido com um pedido novo. É
por isso que `_keepAlive` começa a `false` e só muda em `handleRequest()`.
