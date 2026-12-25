# Tests

None of this is needed to build or to run webserv.

| Command | What it does | Needs |
|---|---|---|
| `make test-unit` | calls the C++ functions directly (`tests/unit`) | |
| `make test` | the above, then talks to the real server (`integration.py`) | python3 |
| `make test-san` | `make test` with the address and undefined behaviour sanitizers | python3 |
| `make valgrind` | the integration tests with the server under valgrind | valgrind |
| `make stress` | random bytes, slow clients, no free descriptors, failing system calls, memory of many scripts, leaks | python3, strace |
| `make siege` | the availability benchmark of the evaluation | siege |
| `make strict` | compiles with many more warnings than the subject asks for | |
| `make rules` | forbidden functions, one `poll()`, `errno`, relinking | nm |

To run only some of them, add a part of their names:

```sh
python3 tests/integration.py ./webserv cgi
python3 tests/stress.py ./webserv poll
```

## Results

| Result | Meaning | Exit status |
|---|---|---|
| `PASS` | the server did what the test expects | 0 |
| `FAIL` | it did not: a defect in the server | 1 |
| `SKIP` | an optional program is missing, so nothing was tested | 0 |
| `ENV` | this machine does not allow the check, so nothing is known | 2 |

A `SKIP` or an `ENV` is never counted as passed.

| Test | Needs | Without it |
|---|---|---|
| `cgi_php`, `cgi_perl` | `php-cgi`, `perl` | `SKIP` |
| `failed_system_calls` | `strace`, and permission to use it | `SKIP`, or `ENV` in some containers |
| `permissions` | a user other than root | `SKIP` |
| descriptor and memory counts | `/proc` (Linux) | `ENV` |
| child processes | `/proc`, or else `ps` | `ENV` |

`make stress` takes about one minute: one test waits for a 30 second timeout and
another one starts the server 43 times. `many_big_scripts` needs about 3 GB of
free memory, for the scripts and the test itself.

`flake.nix`, in the root, installs all these programs for people who use Nix
(`nix develop`).
