#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Usage: scripts/check_size.sh <base>, for example origin/master
set -euo pipefail

git diff --numstat "$1"...HEAD -- . \
    ':(exclude)*.md' ':(exclude)LICENSE' ':(exclude)tests/*.png' |
awk -F '\t' -v max_files=5 -v max_lines=100 -v max_total=150 '
    {
        # An edited line shows as one added and one removed, so count it once.
        lines = ($1 + 0 > $2 + 0) ? $1 + 0 : $2 + 0
        total += lines
        printf "%5d  %s\n", lines, $3
        if (lines > max_lines) {
            printf "TOO BIG: %s has more than %d lines\n", $3, max_lines
            failed = 1
        }
    }
    END {
        printf "%5d  lines in %d files\n", total, NR
        if (NR > max_files) { print "TOO BIG: more than " max_files " files"; failed = 1 }
        if (total > max_total) { print "TOO BIG: more than " max_total " lines in total"; failed = 1 }
        exit failed
    }'
