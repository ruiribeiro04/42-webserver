# Defesa: perguntas

Responde em voz alta, com o código aberto, **antes** de veres as
[respostas](07-DEFESA-RESPOSTAS.md). Regista o que falhaste e repete passados dois
dias.

Para cada pergunta, tenta fazer três coisas: responder, mostrar a função, e dizer
o que aconteceria se ela não estivesse lá.

## Iniciante

1. O que é um servidor HTTP?
2. O que é um descritor de ficheiro?
3. Para que servem `socket()`, `bind()` e `listen()`?
4. O que devolve `accept()`?
5. O que faz o `poll()`?
6. Quantos `poll()` há e quem passa por ele?
7. O que é um pedido HTTP?
8. O que fazem GET, POST e DELETE?
9. Que quer dizer 404? E 405? E 500?
10. Como escolhe o servidor entre dois sites?
11. O que é uma `location`?
12. Para que serve o `Content-Length`?
13. O que é CGI?
14. O que é uma classe e porque é `Client` uma classe e `Request` uma struct?
15. O que acontece se a configuração tiver um erro?
16. O que faz o Ctrl-C?
17. Porque é que o Makefile não recompila sempre tudo?
18. O que é o índice de uma pasta?

## Intermédio

19. Porque são os sockets não bloqueantes, se o `poll()` já diz que estão prontos?
20. O que acontece se um pedido chegar em cinquenta pedaços?
21. Mostra o que acontece quando `send()` envia só uma parte.
22. Porque não consultas `errno` depois de `recv()`?
23. Porque pedes `POLLOUT` só às vezes?
24. O que é a transferência chunked?
25. Porque descodificas o URL antes de verificar o `..`?
26. Para que serve o `fork()` e porque não basta o `execve()`?
27. Porque são precisos dois pipes?
28. Porque fecha o pai as pontas do filho?
29. O que é um zombie e como o evitas?
30. Um script entra em ciclo infinito. Que acontece aos outros clientes?
31. Quem apaga um `Client` e quando?
32. Porque é `_server` uma referência e `_clients` um vector de ponteiros?
33. Porque está o construtor de cópia de `Client` em `private`?
34. Segue um 404 desde o erro até à resposta.
35. Porque se apanha a exceção por referência?
36. Como evitas ter um ficheiro de 1 GB em memória?
37. Que diferença há entre 502 e 504?

## Avançado

38. Porque refazes a lista do `poll()` em cada volta?
39. Mostra um caso em que apagar um cliente a meio da volta causaria um erro.
40. O que acontece quando acabam os descritores?
41. Porque não fecha o servidor logo a ligação depois de um 413?
42. Porque não pode a ponta do filho ter `O_NONBLOCK`?
43. Explica um deadlock possível com um CGI e porque não acontece.
44. Porque é que o `HEAD_TIMEOUT` é um prazo fixo e o `BODY_TIMEOUT` recomeça?
45. Que acontece se `new` falhar?
46. O que é request smuggling e como o evitas?
47. A saída do CGI é guardada toda. Que ganhas e que perdes?
48. Um cliente envia dois pedidos seguidos sem esperar. O que acontece?
49. Porque não usas `lstat()` nem `_exit()`?
50. Se tirasses `FD_CLOEXEC`, que verias?
51. Porque herda uma `location` um `root` escrito depois dela?
52. Que acontece se um ficheiro encolher enquanto o envias?
53. Como acrescentavas *virtual hosts*?
54. Que partes deste projeto mudarias primeiro, e porquê?

## Quando corre mal

Estas são sobre falhas e limites. São as que mais distinguem quem percebeu o código
de quem o leu.

55. Porque verificas o que o `poll()` devolve?
56. Carregas em Ctrl-C com o servidor parado no `poll()`. O que acontece, por ordem?
57. O `poll()` falhou mesmo. Porque fechas os clientes em vez de terminar?
58. Podes usar `errno` depois do `poll()`? O enunciado não o proíbe?
59. O `fcntl()` falha num socket acabado de aceitar. Quem o fecha e o que vê o cliente?
60. Que diferença há entre `O_NONBLOCK` e `FD_CLOEXEC`?
61. Um script escreve 200 MB. O que acontece?
62. Trinta scripts escrevem 60 MB ao mesmo tempo. Porque não gastamos 1,8 GB?
63. Porque tem o limite comum de ser maior do que o limite de um script?
64. Um cliente fecha o browser a meio de um CGI. Quando damos por isso?
65. O processo filho terminou. Como sabemos?
66. Porque pode um cliente receber 304 sem nunca ter enviado uma data?
67. Porque é que basta procurar a etiqueta com `find()`, se o cabeçalho pode ser uma lista?
68. Que diferença há entre um ficheiro normal e um link simbólico?
69. Porque usa o upload `O_EXCL` se já verificámos que o ficheiro não existe?
70. Como se calcula um prazo e que precisão tem?
71. Como sabes que não há fugas de descritores, processos ou memória?
72. Porque não usaste a arquitetura da primeira versão, que gastava menos memória?

## Pedidos de alteração em direto

O avaliador pode pedir uma pequena mudança. Treina com os
[exercícios](08-EXERCICIOS.md) 7 a 11, com cronómetro.

## Antes da defesa

- [ ] `make re` sem avisos, e um segundo `make` que não faz nada
- [ ] `make test` e `make rules` sem falhas
- [ ] `siege` instalado e `make siege` acima de 99.5 %
- [ ] os caminhos de `cgi_path` existem na máquina da defesa
- [ ] as portas de `configs/` estão livres
- [ ] cada membro da equipa explica o percurso 1 e o 6 sem ajuda
