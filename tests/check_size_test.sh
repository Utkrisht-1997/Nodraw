#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail

script="$(cd "$(dirname "$0")/.." && pwd)/scripts/check_size.sh"
repo="$(mktemp -d)"
trap 'rm -rf "$repo"' EXIT
cd "$repo"
git init -q
git config user.name test
git config user.email test@example.com
seq 100 > old.c
git add . && git commit -qm base && git tag base

# expect <pass|fail> <description> <command that makes the change>
expect() {
    git checkout -q --detach base
    eval "$3"
    git add . && git commit -qm change
    result=pass
    bash "$script" base > output.txt || result=fail
    if [ "$result" != "$1" ]; then
        echo "WRONG: $2: expected $1, got $result"
        cat output.txt
        exit 1
    fi
    rm output.txt
    echo "ok: $2 ($result)"
}

expect pass "100 lines in one file" 'seq 100 > a.c'
expect fail "101 lines in one file" 'seq 101 > a.c'
expect pass "150 lines in total" 'seq 75 > a.c; seq 75 > b.c'
expect fail "151 lines in total" 'seq 75 > a.c; seq 76 > b.c'
expect pass "5 files" 'for i in 1 2 3 4 5; do echo x > $i.c; done'
expect fail "6 files" 'for i in 1 2 3 4 5 6; do echo x > $i.c; done'
expect pass "100 edited lines" 'seq 101 200 > old.c'
expect pass "a long document" 'seq 500 > plan.md'
