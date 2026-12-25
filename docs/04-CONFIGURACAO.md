# Configuração

```nginx
server {
	listen 127.0.0.1:8080;
	root www;
	client_max_body_size 1m;
	error_page 404 /errors/404.html;

	location /upload {
		allow_methods POST;
		upload_store www/uploads;
	}
}
```

A sintaxe é a do nginx: `nome valor valor;`, blocos com `{ }` e comentários com
`#`. Não há aspas. Os caminhos são relativos à pasta onde o servidor arranca.

## Diretivas

| Diretiva | Exemplo | Por omissão |
|---|---|---|
| `listen` | `8080` ou `127.0.0.1:8080` | obrigatória; pode repetir-se |
| `root` | `www` | `www` |
| `index` | `index.html index.php` | `index.html` |
| `autoindex` | `on` | `off` |
| `allow_methods` | `GET POST` | `GET HEAD POST DELETE` |
| `client_max_body_size` | `10`, `5k`, `10m`, `1g` | `1m` |
| `upload_store` | `www/uploads` | nenhuma: uploads proibidos |
| `error_page` | `404 /errors/404.html` | página embutida; pode repetir-se |
| `cgi_path` | `.py /usr/bin/python3` | nenhuma; pode repetir-se |
| `return` | `301 /new.html` | só dentro de `location` |

`listen` só existe em `server`. As outras, exceto `return`, funcionam nos dois.

## De texto a objetos

1. `loadConfigFile()` lê o ficheiro.
2. `ConfigTokens` corta-o: `listen 80;` dá `listen`, `80`, `;`. Guarda também a
   linha de cada palavra, para as mensagens de erro.
3. `ConfigParser::parseServer()` lê diretivas até ao `}`.
4. `applySetting()` converte cada uma e guarda-a numa `Location`.

As definições do `server` são guardadas em `defaults`, que também é uma
`Location`. Serve de modelo às outras e é usada quando nenhuma corresponde.

### Porque são as `location` lidas no fim

Uma `location` herda do `server`:

```cpp
Location location = server.defaults;
```

Mas o ficheiro pode ter `root` escrito **depois** da `location`. Por isso, à
primeira passagem, o parser guarda só a posição de cada `location` e salta-a
(`skipBlock()`). No fim do bloco já conhece tudo e volta atrás
(`parseLocations()`).

### Erros

Qualquer função faz `throw std::runtime_error("razão")`. `ConfigParser::parse()`
apanha, junta o nome do ficheiro e a linha, e volta a lançar. O `main()` escreve
a mensagem e sai com 1:

```
webserv: configs/invalid/unknown-directive.conf:3: unknown or misplaced directive 'colour'
```

O servidor nunca arranca com meia configuração.

## Escolher o servidor

Pela porta. Cada socket de escuta sabe a que `ServerConfig` pertence
(`ListeningSocket::config`) e passa-o ao `Client`. O mesmo `host:porta` duas
vezes é um erro, porque não há *virtual hosts*.

## Escolher a location

`findLocation()` percorre a lista e fica com o caminho **mais longo** que contém
o URL.

| URL | `/` | `/files` | `/files/big` | Escolhida |
|---|---|---|---|---|
| `/index.html` | sim | | | `/` |
| `/files/a` | sim | sim | | `/files` |
| `/files/big/a` | sim | sim | sim | `/files/big` |
| `/files2` | sim | não | | `/` |

`/files2` não pertence a `/files`: `contains()` exige igualdade ou uma `/` a
seguir.

## Do URL ao ficheiro

`root` **substitui** o caminho da `location`. É o exemplo do enunciado:

```nginx
location /kapouet {
	root /tmp/www;
}
```

`/kapouet/pouic/toto/pouet` → `/tmp/www/pouic/toto/pouet`

`filePathFor()` faz a conta: `root` + o que sobra do URL. Se a `location` não tem
`root`, o parser usa `<root do server>/<caminho da location>`, por isso
`/files/a.txt` é `www/files/a.txt`. A regra é a mesma nos dois casos.

> O nginx distingue `root` (junta) de `alias` (substitui). O nosso `root` dentro
> de uma `location` comporta-se como o `alias`, porque é isso que o enunciado
> descreve.

## Experimenta

`configs/two-sites.conf` tem dois sites, três portas, a `location /kapouet` e um
limite de 10 bytes:

```sh
./webserv configs/two-sites.conf
curl -i http://127.0.0.1:8080/
curl -i http://127.0.0.1:8081/
curl -i http://127.0.0.1:8080/kapouet/readme.txt
curl -i -d "curto" http://127.0.0.1:8080/upload
curl -i -d "demasiado comprido" http://127.0.0.1:8080/upload
```
