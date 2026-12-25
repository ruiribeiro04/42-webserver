# Arquitetura

O programa é um processo com uma thread. Pergunta ao sistema que sockets e pipes
estão prontos, dá um passo pequeno em cada um e volta a perguntar.

É simples de propósito. Não há classes base, *factories* nem *callbacks*: há
objetos que guardam dados e funções que se chamam umas às outras. Tens de o
conseguir explicar de cor, e cada camada a mais era mais uma coisa para explicar.

## As peças

| Peça | Trabalho | O que **não** faz |
|---|---|---|
| `ConfigTokens` | corta o texto em palavras | não sabe o que é uma diretiva |
| `ConfigSettings` | converte uma diretiva num valor | não sabe de blocos |
| `ConfigParser` | lê os blocos `server` e `location` | não abre sockets |
| `ServerConfig`, `Location` | guardam as regras | não mudam depois do arranque |
| `Server` | `poll()`, `accept()`, tempos-limite | não sabe o que é HTTP |
| `Client` | a vida de uma ligação | não chama `poll()` |
| `RequestParser` | bytes → `Request` | não sabe de ficheiros nem de sockets |
| `BodyReader` | o corpo, com `Content-Length` ou chunked | não sabe de cabeçalhos |
| `RequestHandler` | `Request` → `Response` | não toca em sockets |
| `Upload`, `Multipart` | guardar os ficheiros recebidos | |
| `Pages` | páginas geradas: erros, redireções, listagens | |
| `Response` | estado, cabeçalhos e corpo (ou nome de ficheiro) | não envia nada |
| `ResponseSender` | envia uma resposta aos poucos | não sabe o que está a enviar |
| `CgiProcess` | processo filho e pipes | não sabe o que é HTTP |
| `CgiProtocol` | pedido → variáveis; texto do script → `Response` | não cria processos |
| `HttpError` | "este pedido acaba com o estado N" | |

## Arranque

```mermaid
flowchart TD
    main[main] --> load[loadConfigFile]
    load --> tokens[ConfigTokens]
    tokens --> parser[ConfigParser::parse]
    parser --> configs[vector de ServerConfig]
    configs --> open[Server::openListeningSockets]
    open --> run[Server::run]
    parser -->|erro| stop[mensagem e exit 1]
    open -->|porta ocupada| stop
```

## Ciclo principal

```mermaid
flowchart TD
    A[buildPollList] --> B[waitForEvents: poll]
    B -->|"há eventos"| C[dispatchEvents]
    B -->|"1 s sem nada, ou um sinal"| D[checkTimeouts]
    B -->|"erro a sério"| P[recoverFromPollError]
    P --> D
    C --> D
    D --> E[deleteClosedClients]
    E --> A
    C -->|socket de escuta| F[acceptClient]
    C -->|socket ou pipe de um cliente| G[updateClient]
    G --> H[Client::handleEvents]
```

## Vida de um cliente

```mermaid
stateDiagram-v2
    [*] --> READING_REQUEST: accept
    READING_REQUEST --> SENDING_RESPONSE: pedido completo ou erro
    READING_REQUEST --> RUNNING_CGI: é um script
    RUNNING_CGI --> SENDING_RESPONSE: script acabou, falhou ou demorou
    SENDING_RESPONSE --> READING_REQUEST: keep-alive
    SENDING_RESPONSE --> WAITING_FOR_HANGUP: close
    WAITING_FOR_HANGUP --> CLOSED: cliente desligou ou 2 s
    READING_REQUEST --> CLOSED: cliente desligou
    CLOSED --> [*]: delete
```

## Vida de um pedido

```mermaid
sequenceDiagram
    participant S as Server
    participant C as Client
    participant P as RequestParser
    participant H as RequestHandler
    participant R as ResponseSender
    S->>C: handleEvents(POLLIN)
    C->>C: receiveBytes: recv() para _input
    C->>P: parseHead, applyBodyLimit, parseBody
    P-->>C: false = faltam bytes, true = completo
    C->>H: handle()
    H-->>C: Response
    C->>R: addResponse
    S->>C: handleEvents(POLLOUT)
    C->>R: sendSome: um send()
```

## Execução de um CGI

```mermaid
sequenceDiagram
    participant S as Server
    participant C as Client
    participant G as CgiProcess
    participant X as script
    C->>G: start: 2 pipes, fork, execve
    G->>X: processo filho
    S->>C: POLLOUT no pipe de entrada
    C->>G: writeInput: um write()
    S->>C: POLLIN no pipe de saída
    C->>G: readOutput: um read()
    X-->>G: fim da saída, read() devolve 0
    C->>C: parseCgiOutput e sendResponse
    C->>G: stop: kill e waitpid
```

## Quem é dono de quê

```mermaid
flowchart TD
    main -->|variável local| configs[ServerConfig]
    main -->|variável local| Server
    Server -->|close no destrutor| listeners[sockets de escuta]
    Server -->|new em acceptClient, delete em deleteClosedClients| Client
    Client -->|close no destrutor| socket[socket do cliente]
    Client -->|membro| RequestParser
    Client -->|membro| ResponseSender
    Client -->|membro| CgiProcess
    ResponseSender -->|close no destrutor| file[ficheiro a enviar]
    CgiProcess -->|stop no destrutor| child[pipes e processo filho]
    Client -.->|referência, não é dono| configs
```

Regra única: **quem abre, fecha, e fá-lo no destrutor**. Por isso `delete client`
chega para libertar o socket, o ficheiro, os pipes e o processo.

## Decisões que te vão perguntar

**A lista do `poll()` é refeita em cada volta.** `buildPollList()` pergunta a cada
cliente o que espera (`wantedEvents()`). A alternativa é guardar a lista e
corrigi-la sempre que algo muda; um esquecimento deixa um cliente parado para
sempre. Refazer custa uma passagem pela lista, e o `poll()` já a percorre toda.

**Os clientes só são apagados no fim da volta.** Fechar um socket liberta o seu
número, e o sistema pode dar esse número ao próximo `accept()`. Se apagássemos a
meio, um evento antigo podia ir parar a um cliente novo, e `_pollOwners` ficaria
com ponteiros para memória libertada. `markClosed()` só muda o estado.

**`new` em vez de `std::vector<Client>`.** Um `vector` copia os elementos quando
cresce. Copiar um `Client` daria dois donos ao mesmo socket. Por isso a cópia é
proibida e o `vector` guarda ponteiros.

**A memória é reservada no arranque** (`reserveMemory()`). Depois disso,
`push_back()` não precisa de memória nova e não pode falhar a meio do ciclo.

**Há um máximo de 250 clientes.** Cada um pode usar quatro descritores (socket,
ficheiro e dois pipes) e um processo costuma ter 1024. Com o servidor cheio, os
novos esperam na fila do sistema.

**Se `accept()` falhar, espera-se um segundo.** Sem descritores livres, o socket
de escuta continua "pronto" e o `poll()` voltaria logo: 100 % de CPU sem fazer
nada. `_acceptPausedUntil` evita isso.

**Os erros são exceções.** A função que descobre o problema faz
`throw HttpError(404)`. As do meio não precisam de o reencaminhar. Há dois
níveis: `Client::handleEvents()` responde com uma página de erro;
`Server::updateClient()` apanha tudo o resto (por exemplo, falta de memória),
fecha esse cliente e o servidor continua.

```mermaid
flowchart TD
    A["throw HttpError(404)"] --> B["Client::handleEvents apanha"]
    B --> C["sendError: página de erro"]
    C -->|"outra exceção"| D["Server::updateClient apanha"]
    E["std::bad_alloc, ficheiro que encolheu"] --> D
    D --> F["dropClient: fecha só este cliente"]
    G["erro no arranque, poll sem clientes"] --> H["main apanha: mensagem e exit 1"]
```

**Se o `poll()` falhar a sério, fecham-se todos os clientes.** Só há duas causas
reais: falta de memória no sistema, ou mais descritores do que o limite. As duas
melhoram com uma lista mais pequena. Sem clientes para fechar, o programa termina
com uma mensagem. Ignorar o erro era pior: o `poll()` voltava logo e o servidor
ficava a gastar CPU sem atender ninguém.

**A saída do CGI é guardada toda antes de responder.** Assim sabe-se o tamanho,
a resposta é normal, e um script que rebente a meio ainda dá um 502. O preço é
memória, por isso há dois limites: 128 MB por script e uma conta comum de 256 MB
em `buildPollList()`. O documento [05](05-CGI.md) tem os números.

**Os links simbólicos são seguidos, exceto nos uploads.** Quem os cria é o dono do
site, por isso são de confiança, como no nginx. Num upload é o cliente que escolhe
o nome, por isso `saveFile()` só aceita criar um ficheiro novo.

**Antes de fechar, espera-se pelo cliente** (`WAITING_FOR_HANGUP`). Se houver
bytes recebidos e não lidos, `close()` envia um *reset* e o cliente pode perder a
resposta. Acontece com um upload recusado com 413. Por isso o servidor diz
"acabei" com `shutdown(SHUT_WR)`, deita fora o que ainda chegar e espera até 2 s.
