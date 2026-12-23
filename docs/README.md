# strictnum documentation

Start with the [README](../README.md) for what the library is and how to
install it. This page is the index for everything else.

## Using strictnum

| Read this | When |
|---|---|
| [`TUTORIAL.md`](TUTORIAL.md) | You are new: a guided tour from the first parse to ranges, bases and C++. |
| [`API.md`](API.md) | You need the exact signature, parameter or status for a function. |
| [`grammar.md`](grammar.md) | You need the precise rules: what is accepted, which error wins. |
| [`migration.md`](migration.md) | You are replacing `atoi`, `strtol`, `sscanf`, `strtonum` or `std::from_chars`. |
| [`security.md`](security.md) | You parse untrusted input: what the caller must guarantee. |
| [`integration.md`](integration.md) | You are adding it to a build: copy, CMake, Meson, Bazel, pkg-config, Conan, vcpkg, bindings. |
| [`portability.md`](portability.md) | You target an unusual compiler or platform: what is verified and what is not. |
| [`stability.md`](stability.md) | You want to know what may change in a release. |
| [`benchmarks.md`](benchmarks.md) | You want to measure it on your machine. |
| [`api-inventory.txt`](api-inventory.txt) | Generated list of every public symbol. |

## Examples

Runnable programs live in [`../examples`](../examples): `port.c` (a bounded
command-line value), `kv.c` and `max_lines.c` (hardened line readers),
`tokenize.c` (a list parsed in place), `hexmask.c` (an optional `0x` handled
explicitly), `config_ranges.c` (per-setting ranges) and `cpp_string.cpp`
(`std::string`, overloads and flags).

## Maintaining strictnum

| Read this | When |
|---|---|
| [`TESTING.md`](TESTING.md) | You want to run or extend the verification suite. |
| [`project/engineering-policy.md`](project/engineering-policy.md) | You change code, suppress a warning, or cut a release. |
| [`project/maintenance.md`](project/maintenance.md) | You triage issues, release, or hand the project over. |
| [`project/ecosystem.md`](project/ecosystem.md) | You track which integrations exist and who owns them. |
