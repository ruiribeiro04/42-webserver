# Tests

None of this is needed to build or to run webserv.

| Command | What it does | Needs |
|---|---|---|
| `make test-unit` | calls the C++ functions directly (`tests/unit`) | |
| `make test` | the above, then talks to the real server (`integration.py`) | python3 |
| `make test-san` | `make test` with the address and undefined behaviour sanitizers | python3 |
| `make valgrind` | the integration tests with the server under valgrind | valgrind |
| `make stress` | random bytes, slow clients, no free descriptors, leaks | python3 |
| `make siege` | the availability benchmark of the evaluation | siege |
| `make strict` | compiles with many more warnings than the subject asks for | |
| `make rules` | forbidden functions, one `poll()`, `errno`, relinking | nm |

To run only some integration tests, add a part of their names:

```sh
python3 tests/integration.py ./webserv cgi
```

The PHP and Perl tests do nothing when `php-cgi` or `perl` is not installed.

`flake.nix`, in the root, installs all these programs for people who use Nix
(`nix develop`).
