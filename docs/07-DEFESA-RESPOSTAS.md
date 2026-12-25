# Defesa: respostas

Os números são os das [perguntas](07-DEFESA.md). São respostas curtas para
comparares com a tua, não para decorares.

## Iniciante

### 1. O que é um servidor HTTP?

Um programa que espera por ligações, lê um pedido em texto e devolve uma resposta em texto.

- **Onde:** `main()`, `Server::run()`
- **Erro comum:** Achar que precisa de um browser. Qualquer programa que envie esse texto serve.
- **A seguir:** O que acontece se enviares o texto à mão?
- **Mostra:** `printf 'GET / HTTP/1.0\r\n\r\n' | nc 127.0.0.1 8080`

### 2. O que é um descritor de ficheiro?

Um número inteiro que representa algo aberto pelo processo: ficheiro, pipe ou socket.

- **Onde:** `Client::_socketFd`, `ResponseSender::_fileFd`
- **Erro comum:** Achar que o número é único para sempre. Depois de `close()`, é reutilizado.
- **A seguir:** Onde é que essa reutilização nos podia causar problemas?
- **Mostra:** `ls -l /proc/$(pgrep webserv)/fd`

### 3. Para que servem `socket()`, `bind()` e `listen()`?

Criar o socket, dar-lhe um endereço e uma porta, e pô-lo a receber ligações.

- **Onde:** `openListeningSocket()`, `startListening()` em `srcs/network/Socket.cpp`
- **Erro comum:** Achar que `listen()` aceita clientes. Só cria a fila.
- **A seguir:** Qual delas falha se a porta estiver ocupada?
- **Mostra:** Arranca o servidor duas vezes.

### 4. O que devolve `accept()`?

Um descritor novo, só para aquele cliente. O socket de escuta continua igual.

- **Onde:** `Server::acceptClient()`
- **Erro comum:** Achar que se fala com o cliente pelo socket de escuta.
- **A seguir:** Quem fecha cada um dos dois?

### 5. O que faz o `poll()`?

Recebe uma lista de descritores, adormece até algum estar pronto e marca em `revents` o que aconteceu.

- **Onde:** `Server::waitForEvents()`
- **Erro comum:** Achar que o `poll()` lê os dados. Só avisa.
- **A seguir:** Que diferença há entre `events` e `revents`?
- **Mostra:** `strace -e trace=poll ./webserv`

### 6. Quantos `poll()` há e quem passa por ele?

Um. Sockets de escuta, sockets de clientes e pipes dos CGI. Ficheiros normais não precisam, segundo o enunciado.

- **Onde:** `Server::buildPollList()`
- **Erro comum:** Esquecer os pipes.
- **A seguir:** Porque é que os ficheiros são exceção?
- **Mostra:** `make rules`

### 7. O que é um pedido HTTP?

Linha de pedido, cabeçalhos, linha vazia e, às vezes, um corpo.

- **Onde:** `Request`, `RequestParser::parseHead()`
- **Erro comum:** Esquecer a linha vazia: é ela que marca o fim dos cabeçalhos.
- **A seguir:** Como se sabe onde acaba o corpo?
- **Mostra:** `curl -v`

### 8. O que fazem GET, POST e DELETE?

GET devolve um recurso, POST envia dados, DELETE apaga um recurso.

- **Onde:** `RequestHandler::handle()`
- **Erro comum:** Achar que é o servidor que decide apagar. Só o faz se a `location` permitir.
- **A seguir:** O que devolve um DELETE com sucesso?
- **Mostra:** `curl -i -X DELETE .../uploads/a.txt`

### 9. Que quer dizer 404? E 405? E 500?

Não existe; existe mas não com esse método; falhou do nosso lado.

- **Onde:** `statusText()`
- **Erro comum:** Usar 500 para erros do cliente. Esses são 4xx.
- **A seguir:** Que cabeçalho extra leva o 405?
- **Mostra:** `curl -i -X POST http://127.0.0.1:8080/`

### 10. Como escolhe o servidor entre dois sites?

Pelo endereço e porta a que o cliente se ligou. Cada socket de escuta sabe a que `ServerConfig` pertence.

- **Onde:** `ListeningSocket::config`, `Server::acceptClient()`
- **Erro comum:** Achar que é pelo cabeçalho `Host`. Isso seriam *virtual hosts*, que não temos.
- **A seguir:** O que acontece com a mesma porta em dois blocos?
- **Mostra:** `./webserv configs/two-sites.conf`

### 11. O que é uma `location`?

Um conjunto de regras para uma parte do site: pasta, métodos, limites, CGI.

- **Onde:** `struct Location`
- **Erro comum:** Achar que é uma pasta. É um caminho do URL, que pode apontar para qualquer pasta.
- **A seguir:** O que herda do `server`?

### 12. Para que serve o `Content-Length`?

Diz quantos bytes tem o corpo, para o outro lado saber onde acaba.

- **Onde:** `Response::statusLineAndHeaders()`, `RequestParser::prepareBody()`
- **Erro comum:** Achar que é opcional numa ligação keep-alive.
- **A seguir:** Que alternativa existe?

### 13. O que é CGI?

Um acordo para o servidor executar um programa: o pedido vai por variáveis e `stdin`, a resposta vem por `stdout`.

- **Onde:** `srcs/cgi/`
- **Erro comum:** Achar que é uma linguagem.
- **A seguir:** Que linguagens suportamos?
- **Mostra:** `curl .../cgi-bin/env.py`

### 14. O que é uma classe e porque é `Client` uma classe e `Request` uma struct?

`Client` protege um socket e um estado que só ele pode mudar. `Request` são só dados.

- **Onde:** `Client.hpp`, `Request.hpp`
- **Erro comum:** Dizer que uma `struct` não pode ter métodos. Pode.
- **A seguir:** Qual é a diferença técnica entre as duas?

### 15. O que acontece se a configuração tiver um erro?

O parser lança uma exceção com ficheiro e linha, o `main()` escreve-a e sai com 1. O servidor não arranca.

- **Onde:** `ConfigParser::parse()`, `main()`
- **Erro comum:** Achar que se ignora a linha errada.
- **A seguir:** Porque não arrancar com o resto?
- **Mostra:** `./webserv configs/invalid/bad-port.conf`

### 16. O que faz o Ctrl-C?

Envia `SIGINT`. `requestStop()` muda `g_stopRequested`, o ciclo acaba e os destrutores limpam tudo.

- **Onde:** `Server::run()`, `Server::~Server()`
- **Erro comum:** Achar que o handler fecha os sockets. Só muda uma variável.
- **A seguir:** Porque não se faz a limpeza dentro do handler?

### 17. Porque é que o Makefile não recompila sempre tudo?

O `make` compara datas. As opções `-MMD -MP` geram ficheiros `.d` com os headers de cada `.cpp`.

- **Onde:** `Makefile`
- **Erro comum:** Esquecer os headers: sem os `.d`, mudar um `.hpp` não recompilava nada.
- **A seguir:** O que acontece se mudares `Client.hpp`?
- **Mostra:** `touch includes/network/Client.hpp && make`

### 18. O que é o índice de uma pasta?

O ficheiro servido quando o URL é a pasta, normalmente `index.html`.

- **Onde:** `RequestHandler::findFile()`
- **Erro comum:** Achar que a listagem é a primeira opção. Só aparece se não houver índice e `autoindex` estiver ligado.
- **A seguir:** E se não houver nenhum dos dois?
- **Mostra:** `curl -i http://127.0.0.1:8080/cgi-bin/`

## Intermédio

### 19. Porque são os sockets não bloqueantes, se o `poll()` já diz que estão prontos?

É uma segurança. O estado pode mudar entre o `poll()` e a chamada, e `send()` com muitos bytes bloquearia mesmo com algum espaço livre.

- **Onde:** `setNonBlocking()`
- **Erro comum:** Achar que `O_NONBLOCK` substitui o `poll()`.
- **A seguir:** O que devolveria `recv()` sem dados?

### 20. O que acontece se um pedido chegar em cinquenta pedaços?

Cada `recv()` acrescenta a `_input`. `parseHead()` devolve `false` até ver a linha vazia; `BodyReader` lembra-se do que falta.

- **Onde:** `Client::parseInput()`
- **Erro comum:** Assumir que um `recv()` traz um pedido.
- **A seguir:** E se um `recv()` trouxer dois pedidos?
- **Mostra:** Percurso 7.

### 21. Mostra o que acontece quando `send()` envia só uma parte.

`_bytesSent` avança, `hasPendingData()` continua verdadeiro e o próximo `POLLOUT` continua dali.

- **Onde:** `ResponseSender::sendSome()`
- **Erro comum:** Chamar `send()` num ciclo até acabar. Isso escreve sem passar pelo `poll()`.
- **A seguir:** Porque não se apaga o início de `_buffer` a cada envio?
- **Mostra:** Percurso 8.

### 22. Porque não consultas `errno` depois de `recv()`?

O enunciado proíbe, e não é preciso: o `poll()` disse que estava pronto, por isso um valor negativo é um erro real.

- **Onde:** `Client::receiveBytes()`
- **Erro comum:** Dizer que `errno` é proibido em todo o lado. Pode ser usado depois de `bind()`.
- **A seguir:** Onde o usamos?
- **Mostra:** `grep -rn errno srcs`

### 23. Porque pedes `POLLOUT` só às vezes?

Um socket livre está quase sempre pronto para escrever. O `poll()` voltava logo e gastava 100 % de CPU.

- **Onde:** `Client::wantedEvents()`
- **Erro comum:** Achar que isto falha a regra de vigiar leitura e escrita. A chamada é única e vigia as duas.
- **A seguir:** Quando tem um cliente as duas ao mesmo tempo?
- **Mostra:** `top` com o servidor parado.

### 24. O que é a transferência chunked?

O corpo vem em blocos, cada um com o tamanho em hexadecimal. Um bloco de tamanho 0 acaba.

- **Onde:** `BodyReader`
- **Erro comum:** Ler o tamanho em decimal.
- **A seguir:** O que recebe o CGI?
- **Mostra:** `curl -H 'Transfer-Encoding: chunked' -d @README.md ...`

### 25. Porque descodificas o URL antes de verificar o `..`?

Porque `%2e%2e` também é `..`. Verificar antes deixava-o passar.

- **Onde:** `RequestParser::parseTarget()`, `normalizePath()`
- **Erro comum:** Confiar em que o browser já limpou o caminho. Um atacante não usa browser.
- **A seguir:** E um `%00`?
- **Mostra:** `curl -i --path-as-is http://127.0.0.1:8080/%2e%2e/Makefile`

### 26. Para que serve o `fork()` e porque não basta o `execve()`?

O `execve()` substitui o programa atual. Sem uma cópia do processo, o servidor desaparecia.

- **Onde:** `CgiProcess::start()`
- **Erro comum:** Achar que `fork()` executa o script.
- **A seguir:** O que devolve o `fork()` em cada processo?

### 27. Porque são precisos dois pipes?

Um pipe tem um só sentido: um leva o corpo ao script, outro traz a saída.

- **Onde:** `CgiProcess::openPipes()`
- **Erro comum:** Tentar usar um pipe para os dois.
- **A seguir:** Quantos descritores existem logo a seguir ao `fork()`?

### 28. Porque fecha o pai as pontas do filho?

O `read()` só dá 0 quando todas as pontas de escrita fecharem. Com a do pai aberta, o fim nunca chegava.

- **Onde:** `CgiProcess::closeChildEnds()`
- **Erro comum:** Achar que é só para poupar descritores.
- **A seguir:** O que verias se tirasses essa linha?
- **Mostra:** Tira-a e faz um pedido: 504.

### 29. O que é um zombie e como o evitas?

Um filho que morreu e cujo resultado ninguém recolheu. `stop()` faz sempre `waitpid()`.

- **Onde:** `CgiProcess::stop()`
- **Erro comum:** Achar que `kill()` chega.
- **A seguir:** Este `waitpid()` pode bloquear?
- **Mostra:** `ps --ppid $(pgrep webserv)`

### 30. Um script entra em ciclo infinito. Que acontece aos outros clientes?

Nada. O pipe não fica pronto, e aos 5 s o script é morto e o cliente recebe 504.

- **Onde:** `Client::checkTimeout()`
- **Erro comum:** Achar que o servidor espera pelo script.
- **A seguir:** Onde se muda esse tempo?
- **Mostra:** `curl .../cgi-bin/loop.py` e outro `curl` ao mesmo tempo.

### 31. Quem apaga um `Client` e quando?

`Server::deleteClosedClients()`, no fim da volta. Até lá está só marcado.

- **Onde:** `Client::markClosed()`
- **Erro comum:** Achar que `markClosed()` fecha o socket.
- **A seguir:** Porque não apagar logo?

### 32. Porque é `_server` uma referência e `_clients` um vector de ponteiros?

A configuração existe sempre e não muda. Os clientes não se podem copiar, e um `vector` não guarda referências.

- **Onde:** `Client.hpp`, `Server.hpp`
- **Erro comum:** Dizer que são equivalentes.
- **A seguir:** Que construtor obriga uma referência a ter valor?

### 33. Porque está o construtor de cópia de `Client` em `private`?

Duas cópias fechariam o mesmo socket. Assim o compilador recusa.

- **Onde:** `Client.hpp`, `CgiProcess.hpp`
- **Erro comum:** Achar que falta a implementação por esquecimento.
- **A seguir:** Porque não faz `Request` o mesmo?
- **Mostra:** Tenta copiar um `Client` e compila.

### 34. Segue um 404 desde o erro até à resposta.

`serveFile()` lança, `handleEvents()` apanha, `sendError()` chama `makeErrorResponse()`.

- **Onde:** Percurso 2
- **Erro comum:** Procurar um `if` em cada função do meio. Não há: a exceção atravessa-as.
- **A seguir:** O que acontece a uma exceção que não seja `HttpError`?

### 35. Porque se apanha a exceção por referência?

Por valor, copiava-se só a parte `std::exception` e perdia-se o resto.

- **Onde:** `Client::handleEvents()`, `Server::updateClient()`
- **Erro comum:** Dizer que é só por velocidade.
- **A seguir:** O que faz `throw()` em `what()`?

### 36. Como evitas ter um ficheiro de 1 GB em memória?

`Response` guarda só o nome. `loadFileChunk()` lê 64 KB depois de enviar os anteriores.

- **Onde:** `ResponseSender`
- **Erro comum:** Achar que `stat()` lê o ficheiro.
- **A seguir:** E a saída de um CGI?
- **Mostra:** Vê o `VmRSS` em `/proc/<pid>/status` durante um download.

### 37. Que diferença há entre 502 e 504?

502: o script respondeu mal ou nada. 504: demorou demasiado.

- **Onde:** `parseCgiOutput()`, `Client::checkTimeout()`
- **Erro comum:** Trocar com 500, que é uma falha nossa (por exemplo, no `fork()`).
- **A seguir:** Que código dá um erro de sintaxe no script?
- **Mostra:** `curl -i .../cgi-bin/bad.py`

## Avançado

### 38. Porque refazes a lista do `poll()` em cada volta?

Para não haver duas versões da verdade. O estado está no cliente; a lista é calculada a partir dele.

- **Onde:** `Server::buildPollList()`
- **Erro comum:** Dizer que é lento. O `poll()` já percorre a lista toda.
- **A seguir:** Com 10 000 clientes, o que mudavas?

### 39. Mostra um caso em que apagar um cliente a meio da volta causaria um erro.

Fecha-se o descritor 7; o sistema dá o 7 a um cliente novo; um evento antigo do 7 vai parar ao novo. E `_pollOwners` ficava com um ponteiro inválido.

- **Onde:** `Server::dispatchEvents()`
- **Erro comum:** Falar só da memória e esquecer os números.
- **A seguir:** Porque vêm os sockets de escuta primeiro na lista?

### 40. O que acontece quando acabam os descritores?

`accept()` falha, o socket de escuta continua pronto e o `poll()` nunca adormecia. `_acceptPausedUntil` faz uma pausa de 1 s.

- **Onde:** `Server::canAccept()`
- **Erro comum:** Achar que o cliente é recusado. Fica na fila.
- **A seguir:** E se faltar um para o `pipe()`?
- **Mostra:** `make stress`

### 41. Porque não fecha o servidor logo a ligação depois de um 413?

Se houver bytes recebidos e não lidos, `close()` envia um reset e a resposta pode perder-se. `shutdown(SHUT_WR)` termina só o nosso lado.

- **Onde:** `Client::finishResponse()`
- **Erro comum:** Achar que `close()` espera que os dados cheguem.
- **A seguir:** Quanto tempo esperamos?
- **Mostra:** `curl -H 'Expect:' --data-binary @grande http://.../upload`

### 42. Porque não pode a ponta do filho ter `O_NONBLOCK`?

A opção pertence ao pipe aberto e é partilhada pelas cópias. O `print()` do script falhava com o pipe cheio.

- **Onde:** `CgiProcess::start()`
- **Erro comum:** Achar que é uma propriedade do número, como `FD_CLOEXEC`.
- **A seguir:** Que diferença há entre `F_SETFL` e `F_SETFD`?
- **Mostra:** Muda-a e corre `python3 tests/integration.py ./webserv cgi_post`.

### 43. Explica um deadlock possível com um CGI e porque não acontece.

O script escreve 1 MB antes de ler; nós escrevemos 1 MB antes de ler. Os dois pipes enchem e ambos esperam. O `poll()` vigia os dois, por isso lemos enquanto escrevemos.

- **Onde:** `Server::watchClient()`
- **Erro comum:** Achar que os pipes não têm limite.
- **A seguir:** Que teste cobre isto?
- **Mostra:** `tests/integration.py`, `cgi_that_writes_before_reading`

### 44. Porque é que o `HEAD_TIMEOUT` é um prazo fixo e o `BODY_TIMEOUT` recomeça?

Um cabeçalho é pequeno: quem demora mais de 10 s está a atacar. Um corpo de 1 GB pode demorar minutos e estar a correr bem.

- **Onde:** `Client::parseInput()`
- **Erro comum:** Recomeçar os dois: um byte por segundo ocupava o lugar para sempre.
- **A seguir:** Como se chama esse ataque?

### 45. Que acontece se `new` falhar?

`std::bad_alloc`. Em `acceptClient()` fecha-se o socket; em `updateClient()` perde-se só esse cliente. A memória das listas já estava reservada.

- **Onde:** `Server::reserveMemory()`
- **Erro comum:** Achar que o programa termina. Só se ninguém apanhasse a exceção.
- **A seguir:** Porque não pode `push_back()` falhar ali?
- **Mostra:** `ulimit -v 200000; ./webserv`, e depois pede um script com muita saída

### 46. O que é request smuggling e como o evitas?

Dois servidores discordam sobre onde acaba um pedido, e o resto é lido como outro. Recusamos `Content-Length` com `Transfer-Encoding`, e cabeçalhos destes repetidos.

- **Onde:** `prepareBody()`, `parseHeaderLine()`
- **Erro comum:** Achar que basta escolher um dos dois.
- **A seguir:** Porque fechamos a ligação depois de um 400?

### 47. A saída do CGI é guardada toda. Que ganhas e que perdes?

Ganha-se um `Content-Length` certo, uma resposta igual às outras e a hipótese de responder 502. Perde-se memória (até 128 MB) e o primeiro byte só sai no fim.

- **Onde:** `Client::readCgi()`
- **Erro comum:** Dizer que é sempre melhor. Para vídeo gerado ao vivo não serve.
- **A seguir:** Como farias a alternativa?

### 48. Um cliente envia dois pedidos seguidos sem esperar. O que acontece?

O segundo fica em `_input`. Depois de enviar a primeira resposta, `finishResponse()` chama `parseInput()`.

- **Onde:** `Client::finishResponse()`
- **Erro comum:** Esperar que o `poll()` avise. Os bytes já foram lidos.
- **A seguir:** Pode ser respondido fora de ordem?
- **Mostra:** `python3 tests/integration.py ./webserv pipelined`

### 49. Porque não usas `lstat()` nem `_exit()`?

Não estão na lista do enunciado. Consequência do primeiro: seguimos links simbólicos, como o nginx.

- **Onde:** `tests/rules.sh`
- **Erro comum:** Não saber que limitação isso traz.
- **A seguir:** Que risco tem `std::exit()` no filho?
- **Mostra:** `make rules`

### 50. Se tirasses `FD_CLOEXEC`, que verias?

O script herdava os sockets e ficheiros dos outros clientes. Uma ligação que fechássemos continuava aberta no filho.

- **Onde:** `setCloseOnExec()`
- **Erro comum:** Achar que o `execve()` fecha tudo.
- **A seguir:** Porque sobrevivem o 0 e o 1?
- **Mostra:** `tests/integration.py`, `cgi_inherits_no_descriptor`

### 51. Porque herda uma `location` um `root` escrito depois dela?

As `location` são saltadas na primeira passagem e lidas no fim, já com o `server` completo.

- **Onde:** `ConfigParser::parseLocations()`
- **Erro comum:** Achar que o ficheiro é lido uma só vez, de cima para baixo.
- **A seguir:** O que faz `skipBlock()`?
- **Mostra:** Troca a ordem em `default.conf`.

### 52. Que acontece se um ficheiro encolher enquanto o envias?

O `Content-Length` já foi. `read()` devolve 0, lança-se uma exceção e a ligação fecha: o cliente percebe que está incompleto.

- **Onde:** `ResponseSender::loadFileChunk()`
- **Erro comum:** Achar que se pode mudar o cabeçalho.
- **A seguir:** Porque não enviar zeros?

### 53. Como acrescentavas *virtual hosts*?

Permitir a mesma porta em vários blocos, guardar os nomes e escolher a configuração pelo `Host`, depois do cabeçalho. `Client::_server` deixava de ser fixo.

- **Onde:** `Client::location()`, `Server::acceptClient()`
- **Erro comum:** Achar que basta aceitar `server_name` no parser.
- **A seguir:** Porque teria `_server` de passar a ponteiro?

### 54. Que partes deste projeto mudarias primeiro, e porquê?

Não há resposta certa. Uma boa: enviar a saída do CGI aos poucos; suportar IPv6; `PATH_INFO`. O que conta é justificares o custo.

- **Onde:** [01](01-ARQUITETURA.md)
- **Erro comum:** Responder que está perfeito.
- **A seguir:** Que testes escreverias antes?

## Quando corre mal

### 55. Porque verificas o que o `poll()` devolve?

Se devolver -1, `revents` não diz nada de fiável. E se ignorarmos um erro a sério, o `poll()` volta logo e ficamos num ciclo a gastar CPU sem atender ninguém.

- **Onde:** `Server::waitForEvents()`
- **Erro comum:** Achar que 0 é um erro. É só um segundo sem novidades.
- **A seguir:** Que quatro casos distingues?
- **Mostra:** `make stress`, teste `poll_fails`

### 56. Carregas em Ctrl-C com o servidor parado no `poll()`. O que acontece, por ordem?

O sistema acorda o `poll()` para correr `requestStop()`. O `poll()` devolve -1 com `EINTR`, não se trata nenhum evento, e o `while` vê `g_stopRequested`.

- **Onde:** `Server::run()`, `requestStop()`
- **Erro comum:** Achar que `EINTR` é uma avaria.
- **A seguir:** E se o sinal chegar entre o `while` e o `poll()`?
- **Mostra:** Percurso 19.

### 57. O `poll()` falhou mesmo. Porque fechas os clientes em vez de terminar?

As causas reais são falta de memória ou descritores a mais, e as duas melhoram com uma lista mais curta. O servidor fica vivo. Sem clientes para fechar, não há nada a tentar: termina com uma mensagem.

- **Onde:** `Server::recoverFromPollError()`
- **Erro comum:** Dizer que nunca pode falhar. Baixar o limite de descritores chega.
- **A seguir:** Porque não continuar simplesmente o ciclo?

### 58. Podes usar `errno` depois do `poll()`? O enunciado não o proíbe?

Proíbe-o depois de ler ou escrever. O `poll()` não lê nem escreve.

- **Onde:** `tests/rules.sh`
- **Erro comum:** Usar `errno` depois de `recv()` para ver se foi `EAGAIN`. Isso dá nota 0.
- **A seguir:** Em que ficheiros aparece `errno`?
- **Mostra:** `grep -rn errno srcs`

### 59. O `fcntl()` falha num socket acabado de aceitar. Quem o fecha e o que vê o cliente?

`acceptClient()` lança dentro do seu próprio `try`, e o `catch` fecha o socket. O cliente vê a ligação cair. Os outros não notam.

- **Onde:** `Server::acceptClient()`
- **Erro comum:** Deixar passar: um socket bloqueante podia parar todos.
- **A seguir:** E se falhar no socket de escuta?
- **Mostra:** Percurso 18.

### 60. Que diferença há entre `O_NONBLOCK` e `FD_CLOEXEC`?

O primeiro faz com que a operação volte logo. O segundo fecha o descritor quando o processo troca de programa.

- **Onde:** `srcs/network/Socket.cpp`
- **Erro comum:** Achar que são o mesmo tipo de opção. Um pertence ao que está aberto e é partilhado; o outro pertence ao número.
- **A seguir:** Porque não tem o `stdout` do script nenhum dos dois?

### 61. Um script escreve 200 MB. O que acontece?

Lemos até aos 128 MB. O pedaço que os ultrapassaria não é guardado: 502, script morto, memória libertada.

- **Onde:** `CgiProcess::readOutput()`
- **Erro comum:** Achar que o cliente recebe os primeiros 128 MB. Não recebe nada deles.
- **A seguir:** Porque se verifica antes de guardar?
- **Mostra:** `python3 tests/integration.py ./webserv output_limit`

### 62. Trinta scripts escrevem 60 MB ao mesmo tempo. Porque não gastamos 1,8 GB?

Cada volta soma o que os clientes têm guardado, do mais antigo para o mais novo. Passados os 256 MB, os seguintes não são lidos e ficam parados no `print()`. Só os que têm menos de 1 MB passam sempre.

- **Onde:** `Server::buildPollList()`
- **Erro comum:** Achar que os bytes se perdem. Ficam no pipe e no script.
- **A seguir:** Porque não paramos todos quando o total passa do limite?
- **Mostra:** `make stress`, teste `many_big_scripts`

### 63. Porque tem o limite comum de ser maior do que o limite de um script?

O cliente mais antigo só conta consigo próprio. Se pudesse encher a conta sozinho, deixava de ser lido e nunca acabava.

- **Onde:** `MAX_BUFFERED_BYTES`, `MAX_OUTPUT_SIZE`
- **Erro comum:** Achar que são o mesmo limite escrito duas vezes.
- **A seguir:** O que verias se os trocasses?

### 64. Um cliente fecha o browser a meio de um CGI. Quando damos por isso?

Se a ligação se partir, logo. Se fechar normalmente, só quando tentarmos responder: no máximo 5 s depois.

- **Onde:** `Client::wantedEvents()`, `Client::handleSocket()`
- **Erro comum:** Dizer que o script fica a correr para sempre.
- **A seguir:** Porque não vigiar `POLLIN` durante o CGI?
- **Mostra:** Percurso 17.

### 65. O processo filho terminou. Como sabemos?

Não perguntamos pelo processo: o `read()` devolve 0 quando a última ponta de escrita fecha. Só depois chamamos `waitpid()`.

- **Onde:** `CgiProcess::readOutput()`, `CgiProcess::stop()`
- **Erro comum:** Achar que vem um sinal. `SIGCHLD` é ignorado por omissão.
- **A seguir:** O que acontece se o script fechar o `stdout` e continuar?

### 66. Porque pode um cliente receber 304 sem nunca ter enviado uma data?

Enviou a etiqueta em `If-None-Match`, ou um `*`. O servidor compara-a com a do ficheiro.

- **Onde:** `matchesETag()`
- **Erro comum:** Achar que o servidor se lembra do que enviou. Não guarda nada: volta a calcular.
- **A seguir:** O que muda a etiqueta?
- **Mostra:** `curl -i -H 'If-None-Match: *' http://127.0.0.1:8080/`

### 67. Porque é que basta procurar a etiqueta com `find()`, se o cabeçalho pode ser uma lista?

As aspas fazem parte da etiqueta e não podem aparecer dentro de outra. Se a nossa, com as duas aspas, está no texto, é uma das etiquetas da lista.

- **Onde:** `matchesETag()`
- **Erro comum:** Esquecer o `*`, que quer dizer "qualquer versão, desde que exista".
- **A seguir:** O que acontece ao `W/`?

### 68. Que diferença há entre um ficheiro normal e um link simbólico?

O link só contém o caminho de outro ficheiro. `stat()` segue-o e descreve o destino, por isso não os distinguimos.

- **Onde:** `isRegularFile()`
- **Erro comum:** Achar que apagar um link apaga o destino.
- **A seguir:** Que função os distinguia e porque não a usamos?
- **Mostra:** `ln -s /etc/hostname www/files/link`

### 69. Porque usa o upload `O_EXCL` se já verificámos que o ficheiro não existe?

`fileExists()` segue os links: um link partido parece não existir, e escrever nele criava o destino. `O_CREAT | O_EXCL` só aceita criar um nome novo.

- **Onde:** `saveFile()` em `srcs/http/Upload.cpp`
- **Erro comum:** Achar que a verificação anterior passou a ser inútil. É ela que dá o 409.
- **A seguir:** Quem podia ter criado esse link?
- **Mostra:** Teste `an_upload_never_writes_through_a_link`

### 70. Como se calcula um prazo e que precisão tem?

`std::time(NULL)` mais os segundos. Conta segundos inteiros e o `poll()` pode dormir um: 5 s são entre 4 e 6.

- **Onde:** `Client::restartTimer()`, `Client::checkTimeout()`
- **Erro comum:** Dizer que há um temporizador por cada limite. Há um `_deadline` por cliente.
- **A seguir:** O que acontece se acertarem o relógio do computador?

### 71. Como sabes que não há fugas de descritores, processos ou memória?

Por desenho: quem abre fecha no destrutor. Por testes: contamos `/proc/<pid>/fd` e os filhos antes e depois, com valgrind, e com 43 falhas provocadas.

- **Onde:** `Client::~Client()`, `tests/stress.py`
- **Erro comum:** Responder só "o valgrind não se queixa". Não vê tudo, por exemplo um descritor esquecido até ao fim.
- **A seguir:** Que recurso não tem destrutor nosso?
- **Mostra:** `make stress`

### 72. Porque não usaste a arquitetura da primeira versão, que gastava menos memória?

Enviava o CGI aos poucos, com cerca de 250 linhas só para isso. Preferimos menos código, com um teto conhecido.

- **Onde:** [05](05-CGI.md)
- **Erro comum:** Dizer que a nossa é melhor em tudo. Gasta mais memória.
- **A seguir:** Em que caso escolhias a outra?
