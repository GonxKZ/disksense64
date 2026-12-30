# Contributing

Before you start a big change, open an [issue](https://github.com/GonxKZ/disksense64/issues) and say what you want to do, in English or in Spanish. Security problems do not go there: [SECURITY.md](SECURITY.md) says how to report them. The [code of conduct](CODE_OF_CONDUCT.md) applies everywhere in the project.

The [README](../README.md) says how to build the programs. [DEVELOPMENT.md](DEVELOPMENT.md) says how to add code and tests, and has the commands to run before you push. Both are in Spanish.

## What a change needs

- If it fixes a bug, a test that fails without it.
- If people can notice it, a line in [CHANGELOG.md](../CHANGELOG.md), in English, and the page of the [guide](guia) up to date, in Spanish.
- A pull request with a single subject. The template asks what was wrong, what changes and how it has been tested.
- The branch, the commits and the pull request in English. The name of the branch starts with the type of change, as in `fix/keep-names-in-trash`. The commits follow [Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/), as in `fix(scan): skip the folders that cannot be read`. The types are `feat`, `fix`, `refactor`, `perf`, `test`, `docs`, `build`, `ci`, `security`, `style` and `chore`.

No machine checks this part. The person who reviews the change does.

## What the CI checks

A pull request can be merged when the check `required` has passed, the branch has everything that `master` has, and no conversation is open. `required` waits for all these jobs:

| Job | What it checks |
|---|---|
| GCC and Clang | Both programs build without warnings and pass their tests, also when they are optimized. With GCC, the window opens and stays open, and Valgrind finds no errors in it. |
| Sanitizers | While the tests run, ThreadSanitizer finds no data races in the console, and AddressSanitizer and UndefinedBehaviorSanitizer find no wrong use of memory or undefined behaviour in either program. |
| Coverage | The tests pass, and a report shows which lines they run. There is no minimum. |
| Windows, with MinGW | The console and its tests build for Windows without warnings. Nobody runs them there yet. |
| README | The commands that build the programs work in an empty Ubuntu. |
| Lint | The lines that change follow `.clang-format`. ShellCheck has nothing to say about the shell scripts that change, nor clang-tidy about the C++ code that is built. |
| Security | There are no secrets in the history and no mistakes in the workflows. The code copied from other projects has no published advisories. Neither do the dependencies that change, and their licences are among those accepted. CodeQL finds no security errors in the two programs. |

[ci.yml](../.github/workflows/ci.yml) and [security.yml](../.github/workflows/security.yml) have the command of each check, and most of them also work on your computer. For example, `.github/scripts/find-secrets.sh` looks for secrets, and needs Docker. CodeQL and the review of the dependencies only run on GitHub.
