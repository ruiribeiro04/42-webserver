# Começa aqui

Este guia explica o webserv tal como está no repositório. O código não tem
comentários: os nomes dizem **o quê**, estes documentos dizem **porquê**.

O teste de cada etapa é simples. Fecha o editor e responde à pergunta em voz
alta. Se não conseguires, volta atrás antes de avançar.

## Antes de ler código

```sh
make && ./webserv
```

Abre <http://127.0.0.1:8080/> e, noutro terminal:

```sh
curl -v http://127.0.0.1:8080/
```

As linhas com `>` são o pedido. As linhas com `<` são a resposta. Um servidor
HTTP lê as primeiras e escreve as segundas. O resto do projeto existe porque os
bytes chegam aos pedaços e há muitos clientes ao mesmo tempo.

## Ordem de leitura

Lê sempre o `.hpp` antes do `.cpp`: o header mostra o que a classe promete.

| # | Ficheiros | Lê antes | Só avanças quando souberes responder |
|---|---|---|---|
| 1 | `srcs/main.cpp` | — | O que acontece se a configuração tiver um erro? |
| 2 | `includes/config/ServerConfig.hpp` | [04](04-CONFIGURACAO.md) | Que diferença há entre `ServerConfig` e `Location`? |
| 3 | `includes/network/Server.hpp`, `srcs/network/Server.cpp` | [02](02-SOCKETS-E-POLL.md) | O que faz cada chamada dentro do `while` de `run()`? E se o `poll()` devolver -1? |
| 4 | `includes/network/Client.hpp` | [01](01-ARQUITETURA.md) | Em que estados pode estar um cliente e o que o faz mudar? |
| 5 | `srcs/network/Client.cpp`, até `handleRequest()` | — | Onde ficam os bytes de meio pedido? |
| 6 | `includes/http/Request.hpp`, `srcs/http/RequestParser.cpp` | [03](03-HTTP.md) | Como sabe o parser que o cabeçalho acabou? |
| 7 | `srcs/http/BodyReader.cpp` | — | E que o corpo acabou? (duas respostas) |
| 8 | `srcs/http/RequestHandler.cpp`, `srcs/http/Upload.cpp` | — | Que funções correm para `DELETE /a.txt`? |
| 9 | `srcs/http/Response.cpp`, `srcs/http/Pages.cpp` | — | Quem abre o ficheiro que vai ser enviado? |
| 10 | `srcs/network/ResponseSender.cpp` | — | O que acontece se `send()` só enviar metade? |
| 11 | `srcs/cgi/CgiProcess.cpp`, `srcs/cgi/CgiProtocol.cpp` | [05](05-CGI.md) | Porque há dois pipes e quatro descritores? |
| 12 | `srcs/network/Socket.cpp` | — | O que faz cada chamada antes de `listen()`, e quem fecha o socket se uma falhar? |
| 13 | `srcs/config/ConfigTokens.cpp`, `ConfigSettings.cpp`, `ConfigParser.cpp` | — | Porque são as `location` lidas no fim? |

`srcs/utils` e `srcs/http/{Url,MimeType,Multipart,HttpError}.cpp` são funções
pequenas. Lê-as quando aparecerem numa chamada.

## Onde está cada coisa

| Pergunta | Função |
|---|---|
| Onde começa o programa? | `main()` |
| Onde se lê a configuração? | `loadConfigFile()` → `ConfigParser::parse()` |
| Onde se cria o socket de escuta? | `openListeningSocket()` |
| Onde está o `poll()`? | `Server::waitForEvents()` |
| Onde se aceita um cliente? | `Server::acceptClient()` |
| Onde se recebem bytes? | `Client::receiveBytes()`, para `_input` |
| Onde se interpreta o pedido? | `Client::parseInput()` → `RequestParser` |
| Onde se escolhe a `location`? | `ServerConfig::findLocation()`, chamada por `Client::location()` |
| Onde se cria a resposta? | `RequestHandler::handle()` |
| Onde se executa o CGI? | `Client::startCgi()` → `CgiProcess::start()` |
| Onde se enviam bytes? | `ResponseSender::sendSome()` |
| Onde se fecha a ligação? | `Server::deleteClosedClients()` → `Client::~Client()` |
| O que acontece quando algo falha? | `throw HttpError(...)`, apanhado em `Client::handleEvents()` |
| E se for o próprio `poll()` a falhar? | `Server::recoverFromPollError()` |
| Onde se decide um 304? | `matchesETag()`, em `RequestHandler.cpp` |
| Onde se limita a memória dos CGI? | `CgiProcess::readOutput()` e `Server::buildPollList()` |

## As cinco ideias que explicam o resto

Se só tiveres uma hora, percebe estas. Cada uma tem uma função onde a podes ver.

| Ideia | Vê em | Explicada em |
|---|---|---|
| Nunca esperar: perguntar primeiro ao `poll()` | `Server::run()` | [02](02-SOCKETS-E-POLL.md) |
| Os bytes chegam e partem aos bocados | `Client::receiveBytes()`, `ResponseSender::sendSome()` | [02](02-SOCKETS-E-POLL.md) |
| Quem abre, fecha, no destrutor | `Client::~Client()` | [01](01-ARQUITETURA.md) |
| Um erro num pedido é um `throw`, transformado em resposta num só sítio | `Client::handleEvents()` | [06](06-CPP98.md) |
| Tudo tem um limite: tempo, tamanho e memória | `Client::checkTimeout()`, `Server::buildPollList()` | [02](02-SOCKETS-E-POLL.md), [05](05-CGI.md) |

## Os documentos

| Documento | Para quê |
|---|---|
| [01 Arquitetura](01-ARQUITETURA.md) | as classes, os diagramas e as decisões |
| [02 Sockets e poll](02-SOCKETS-E-POLL.md) | rede, a partir do zero |
| [03 HTTP](03-HTTP.md) | o protocolo, com exemplos em bruto |
| [04 Configuração](04-CONFIGURACAO.md) | todas as diretivas e como são lidas |
| [05 CGI](05-CGI.md) | processos, pipes e variáveis de ambiente |
| [06 C++98](06-CPP98.md) | cada conceito dos módulos CPP, num sítio real |
| [07 Defesa](07-DEFESA.md) | perguntas; as [respostas](07-DEFESA-RESPOSTAS.md) estão à parte |
| [08 Exercícios](08-EXERCICIOS.md) | prática; as [soluções](08-EXERCICIOS-SOLUCOES.md) estão à parte |
| [09 Percursos](09-PERCURSOS.md) | dezanove situações seguidas função a função |
| [Folha de avaliação](eval-sheet.md) | o que o avaliador vai verificar |

## Plano de estudo

1. **Dia 1:** etapas 1 a 5 e documento 02. Exercícios 1 a 3.
2. **Dia 2:** etapas 6 a 10 e documento 03. Percursos 1 a 5 e 13.
3. **Dia 3:** etapa 11 e documento 05. Percursos 6, 10, 15 e 17.
4. **Dia 4:** etapas 12 e 13, documentos 04 e 06. Percursos 18 e 19, exercícios 6 a 8.
5. **Dia 5:** perguntas da defesa com um colega, sem ver as respostas.

Volta às perguntas que falhaste passados dois dias. Reconhecer uma resposta é
fácil; na defesa vais ter de a produzir.
