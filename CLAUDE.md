# Nodraw
Node based drawing and editing tool

## Development Instructions
1. Break every feature into the smallest tasks possible.
2. Each task must be complete on its own: the project builds, all tests pass, and the change is visible enough for the owner to verify it. Every pull request says how to check it and what result to expect. Every example must look exactly like its picture in `tests/pictures`. Replace one only if it is meant to change, and say why in the pull request.
3. Each task changes at most 5 files, 100 lines per file, and about 150 lines in total, including tests. Documents and test images don't count. If a task needs more, split it or ask first.
4. Comment only on code that is not obvious. Explain why, not what. Always state who frees allocated memory.
5. Keep each comment to two lines at most, concise and precise.
6. Put longer explanations, including new C ideas, in the pull request description, not in the code.
7. Claude merges its own pull requests, but only when all four checks pass. The owner doesn't review or test them, so every pull request must be tried in the real window before, and says honestly what was not tried.
