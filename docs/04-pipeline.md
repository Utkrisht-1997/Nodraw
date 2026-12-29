# Pipeline and releases

Status: draft 1, for review.

## From change to release

```
Branch --> Pull request --> Automatic checks --> Owner review --> master --> Release
```

Nothing goes straight to `master`. A change is merged only when the checks pass and
the owner has approved it.

## Checks on every pull request

| Check | Why |
|---|---|
| Builds on Windows | The main platform |
| Builds on Linux | Keeps the code portable, and finds memory leaks, which the Windows checker can't |
| No compiler warnings | Many C bugs first appear as warnings |
| All tests pass | Old features keep working |
| Memory checks | Tests stop with an error on memory mistakes |
| Change size (piece 2) | Enforces the limits in `CLAUDE.md` |

The size check counts an edited line once, and skips documents and test images.
Run it before pushing with `bash scripts/check_size.sh origin/master`.

Debug builds have memory checks switched on. Release builds are the fast version
users get. Both are built and tested.

## Versions

| Stage | Example | When |
|---|---|---|
| Alpha | `0.1.0-alpha.1` | From now until there is something to demonstrate |
| Beta | `0.2.0-beta.1` | From M2: nodes connect on screen with a live preview (proposed) |
| Full release | `1.0.0` | M4: the first version in the plan is complete |

- The last number goes up with each alpha or beta: `alpha.1`, `alpha.2`.
- After 1.0.0: `1.0.1` is a fix, `1.1.0` adds features, and `2.0.0` means older
  project files may need converting.
- The version is written in one place, `CMakeLists.txt`.

## Making a release

1. A small pull request changes the version number.
2. After merging, the owner adds a matching tag, such as `v0.1.0-alpha.1`.
3. GitHub builds and tests that version again, then publishes a Windows zip with a
   list of changes. Alpha and beta versions are marked as pre-releases.

A release stops if the tag and the version in the code don't match.

## Pieces

| # | Piece | How the owner checks it |
|---|---|---|
| 1 | Build, tests and checks (also M1 session 1) | The pull request shows green checks |
| 2 | Change size check | A too-large test change is refused |
| 3 | Release workflow | `v0.1.0-alpha.1` appears with a zip that runs |

After piece 1 is merged, the owner turns on protection for `master` in the GitHub
settings, so a pull request with failed checks can't be merged.
