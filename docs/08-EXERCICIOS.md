# Exercícios

Escreve a tua previsão **antes** de experimentar. Errar a previsão é o que ensina.
As [soluções](08-EXERCICIOS-SOLUCOES.md) estão à parte.

Trabalha num ramo só para isto: `git switch -c exercicios`. No fim de cada um,
`make test`.

## Ler

**1. Seguir um pedido.** Sem correr nada, escreve por ordem as funções chamadas
para `HEAD /files/`. Confirma com `gdb` ou com mensagens temporárias.

**2. Prever.** O que responde o servidor, com `configs/default.conf`, a cada um?

```sh
curl -i http://127.0.0.1:8080/files
curl -i http://127.0.0.1:8080/files2
curl -i http://127.0.0.1:8080/uploads/%2e%2e/index.html --path-as-is
curl -i -X DELETE http://127.0.0.1:8080/index.html
curl -i -d x http://127.0.0.1:8080/files/
printf 'GET / HTTP/1.1\r\n\r\n' | nc 127.0.0.1 8080
```

**3. Um ponteiro.** Em `Server::watch()`, quando é `client` igual a `NULL`? O que
aconteceria em `dispatchEvents()` se a ordem da lista mudasse e um socket de
escuta ficasse depois de um cliente?

**4. Uma referência.** `RequestHandler` guarda `const Request &_request`. De quem é
esse `Request`? Escreve uma alteração de duas linhas que deixasse a referência a
apontar para memória inválida.

**5. Vida de um objeto.** Diz quando é construído e destruído cada um: `Server`,
`Client`, `Response` em `readCgi()`, `CgiProcess`, `HttpError`.

## Observar

**6. Escrita parcial.** Cria um ficheiro de 20 MB em `www/files` e corre:

```sh
strace -e trace=sendto,poll -o /tmp/log ./webserv
curl --limit-rate 1M -o /dev/null http://127.0.0.1:8080/files/grande
```

Encontra em `/tmp/log` um `sendto` que devolveu menos do que pediu. O que vem logo
a seguir, e porquê?

## Alterar

**7. Um cabeçalho novo.** Faz com que todas as respostas tenham
`X-Powered-By: 42`. Quantas linhas mudas? Porque não precisas de tocar em
`Pages.cpp`?

**8. Um tempo-limite.** Muda o prazo dos cabeçalhos para 3 s. Prevê o que recebe
quem se liga e não envia nada, e quem envia só `GET / HT`.

**9. Uma diretiva.** Acrescenta `cgi_timeout 10;`, em segundos, por `server` e por
`location`. Por omissão, 5.

**10. Um método.** Implementa `OPTIONS`: responde 204 com o cabeçalho `Allow`, se
a `location` o permitir.

**11. Um limite.** Limita a 5 o número de ficheiros por formulário. Que código
respondes?

## Investigar

**12. Um pedido que falha.** Um colega diz: "o meu script dá sempre 502, mas no
terminal funciona". Escreve quatro causas possíveis e como distingues cada uma.

**13. Explicar um CGI.** Desenha os dois processos e os quatro descritores logo a
seguir ao `fork()`, e outra vez quando o script começa a correr.

**14. E se não estivesse lá?** Para cada linha, prevê o que muda. Depois tira-a,
compila e confirma.

| | Linha | Onde |
|---|---|---|
| a | `closeChildEnds();` | `CgiProcess::start()` |
| b | `std::signal(SIGPIPE, SIG_IGN);` | `Server::run()` |
| c | `parseInput();` | `Client::finishResponse()` |
| d | `if (segment == "..") throw HttpError(400);` | `normalizePath()` |
| e | `if (_sender.hasPendingData())` | `Client::wantedEvents()`, pedindo sempre `POLLOUT` |
| f | o corpo de `deleteFile()` que verifica `isDirectory()` | `RequestHandler::deleteFile()` |
