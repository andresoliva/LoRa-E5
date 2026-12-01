## What and why
<!-- One or two sentences. Link the issue so it closes on merge. -->
Fixes #

## How it was tested
- [ ] New or updated test fails on `develop` and passes here
- [ ] `make test` and `make lint` run locally (lint may still fail on known issues)
- [ ] Board-tested, if the issue has `needs-hardware`: board, band, example used

## Review checklist
- [ ] Every buffer write is bounded by the destination size
- [ ] Return values of AT calls are checked, or ignored on purpose with a comment
- [ ] No new compiler or cppcheck warnings
- [ ] Public API unchanged, or the change is noted in CHANGELOG under the right section
- [ ] CHANGELOG.md has a line under `[Unreleased]` (not needed for docs/ci/chore)
- [ ] No unrelated changes in the diff
- [ ] Branch rebased on the latest `develop`
