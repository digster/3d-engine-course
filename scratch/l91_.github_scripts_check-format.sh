#!/bin/bash
# check-format.sh [BASE] — are the lines this branch changed in the house style?
#
# Lesson 9.1 §8. Only the lines a change touched are looked at, so nobody is asked to
# reformat a file they made one edit in. BASE is what the change is measured from: by
# default the point where this branch left origin/main. Nothing older than .clang-format
# itself is ever held to it.
#
#     bash .github/scripts/check-format.sh              # report
#     git clang-format "$(git merge-base origin/main HEAD)"   # fix
set -eu
cd "$(dirname "$0")/../.."

born=$(git log --diff-filter=A --format=%H -1 -- .clang-format)
if [ -z "$born" ]; then echo "check-format: .clang-format is not committed yet"; exit 0; fi

base=${1:-$(git merge-base origin/main HEAD 2> /dev/null || true)}
[ -z "$base" ] && base=$(git rev-parse HEAD^)
# On the main branch itself there is no branch to measure: look at the last commit.
[ "$base" = "$(git rev-parse HEAD)" ] && base=$(git rev-parse HEAD^)
if git merge-base --is-ancestor "$base" "$born"; then base=$born; fi

out=$(git clang-format --diff --extensions cpp,hpp "$base" -- engine demos tests || true)
case "$out" in
    "" | "no modified files to format" | "clang-format did not modify any files")
        echo "check-format: every line changed since $(git rev-parse --short "$base") is in the house style" ;;
    *)  echo "$out"
        echo
        echo "check-format: the lines above are not in the house style."
        echo "    git clang-format $(git rev-parse --short "$base")      fixes them"
        exit 1 ;;
esac
