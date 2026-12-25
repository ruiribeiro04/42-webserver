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

## Falhas e limites

**15. Prever um pedido condicional.** A etiqueta de `/style.css` é `"248-17"`. Que
código dá cada um destes `If-None-Match`?

| | Valor |
|---|---|
| a | `"248-17"` |
| b | `"1-1", W/"248-17"` |
| c | `*` |
| d | `*`, mas pedindo `/nada.css` |
| e | `248-17`, sem aspas |
| f | `"x248-17"` |

**16. Quem fecha?** Para cada falha, diz que função fecha o quê. Não corras nada.

| | Falha |
|---|---|
| a | `bind()` devolve -1 |
| b | `fcntl()` falha no segundo pipe de um CGI |
| c | `fork()` devolve -1 |
| d | `new Client` lança `std::bad_alloc` |

**17. Fazer contas à memória.** Quatro clientes esperam por scripts e têm guardados,
do mais antigo para o mais novo: 90 MB, 100 MB, 70 MB e 5 MB.

a) Que scripts são lidos na próxima volta?
b) O primeiro acaba e recebe a resposta toda. E agora?
c) O que acontecia se a ordem fosse 5, 70, 100, 90?

**18. Do throw ao catch.** Lista, por ordem, as funções que uma exceção atravessa em
cada caso, e quem a apanha.

a) `GET /nada.html`
b) o ficheiro encolheu enquanto era enviado
c) a porta 8080 está ocupada

**19. URL ou caminho?** Com `configs/two-sites.conf`, diz que ficheiro é aberto por
`GET /kapouet/readme.txt`. Depois cria em `www/files` um link simbólico para
`/etc/hostname`, pede-o, e explica o que viste. No fim,
acrescenta `allow_methods GET DELETE;` a `location /kapouet` e apaga-o com um
`DELETE /kapouet/<nome do link>`. O que aconteceu a `/etc/hostname`?

**20. Provocar uma falha.** Com `strace` instalado, faz falhar o terceiro `fcntl()`
do servidor:

```sh
strace -e trace=fcntl -e inject=fcntl:error=EPERM:when=3 ./webserv
```

A que descritor corresponde? Prevê o que verá o primeiro cliente, e o segundo.
Confirma com `curl`.

**21. Escrever um teste.** O servidor responde 304 a um `HEAD` com
`If-None-Match: *`? Escreve o teste em `tests/unit/handler_test.cpp`. Antes de o
correr, faz com que falhe de propósito, para teres a certeza de que testa alguma
coisa.

**22. Um limite teu.** Os scripts que esperam pela vez de ser lidos recebem 504 ao
fim de 5 segundos. Que alteração lhes dava mais tempo sem mudar o limite dos
outros? Que problema criavas?
