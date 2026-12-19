# Test policy

The repository follows TDD, but "red" is a **local** state. A commit must always
be green.

## Rules

1. **Red on the desk, green in git.** Write the failing test, watch it fail,
   implement until it passes, then commit. Never commit while a test fails.
2. **Tests are frozen once green.** Weakening or deleting an assertion to make a
   commit possible is forbidden. If a test is genuinely wrong, the commit that
   changes it must explain why in its message and be reviewed by the other
   author.
3. **No retrofitting tests.** Tests describe the contract we want, not the
   behaviour we happen to have written.
4. **No `sleep` as synchronisation.** Servers are started on ephemeral ports and
   polled until ready; every wait has a hard timeout.
5. **Every bug found in a manual test becomes an automated test** before the fix
   is committed.
6. **No network access in tests.** Everything runs against `127.0.0.1`.
7. **Deterministic fuzzing.** Random corpora use fixed seeds and are committed.
8. **Coverage is a diagnostic, not a target.** A phase gate requires the tests of
   that phase to pass, not a percentage.

## Commands

| Command | Scope | When |
|---|---|---|
| `make test-fast` | unit tests (C++98) | pre-commit hook, every save cycle |
| `make test` | unit + integration | before pushing to `dev` |
| `make test-san` | ASan/UBSan build of the same suites | phases that touch memory or I/O |
| `make check` | build + no-relink + tests + compliance + valgrind smoke | before merging into `main` |
| `make siege` | load/availability (once implemented) | phase 8 onwards |

## Reports

`make test` writes machine-readable artefacts to `reports/` (ignored by git).
`make dashboard` consumes them so `docs/dashboard.html` can never claim more than
the tests prove.
