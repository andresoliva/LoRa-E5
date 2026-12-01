# Contributing

## Branches (Git Flow)

| Branch | Created from | PR into | Merge button |
| --- | --- | --- | --- |
| `fix/<issue>-<slug>`, `feat/<issue>-<slug>`, `chore/<slug>` | `develop` | `develop` | Rebase and merge |
| `release/<version>` | `develop` | `main` | Merge, then tag `v<version>` and back-merge `main` into `develop` |
| `hotfix/<version>` | `main` | `main` | Merge, then tag and back-merge into `develop` |

`develop` is the default branch. Both `develop` and `main` only change through pull requests
with green CI. Before opening a PR, rebase on the latest `develop`:

```bash
git fetch origin
git rebase origin/develop
```

## Fixing a bug

1. Write a host test in `test/test_<area>.cpp` that fails on `develop` (see `test/README.md`).
   Commit it on its own: `test(<area>): reproduce ...`.
2. Fix the code. Commit: `fix(<area>): ...` with `Fixes #<issue>` in the body.
3. Add a line under `[Unreleased]` in `CHANGELOG.md`.
4. Run `make test` and `make lint`, push, and open the PR. The template has the review checklist.

## Commit messages

[Conventional Commits](https://www.conventionalcommits.org/): `fix:`, `feat:`, `test:`, `docs:`,
`ci:`, `chore:`, with an optional scope such as `fix(parser):`. Add `!` (`feat!:`) for a change
that breaks existing sketches.

## Versions

[Semantic Versioning](https://semver.org/). The version changes only in a release branch:
`library.properties` and the CHANGELOG heading move together, and the tag `v<version>` must
match `library.properties` exactly.

## Running the tests

```bash
make test        # host tests against the Wio-E5 simulator
make test SAN=1  # with AddressSanitizer and UBSan (Linux, WSL, CI)
make lint        # cppcheck and the '=+' check
```
