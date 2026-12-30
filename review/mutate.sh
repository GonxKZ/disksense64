#!/usr/bin/env bash
# Breaks one line at a time and says whether its test notices it: mutate.sh <file with a fault in each line, separated by tabs>
while IFS=$'\t' read -r tests file expression what; do
    [ -n "$tests" ] || continue
    perl -0pi -e "$expression" "$file"
    if git diff --quiet -- "$file"; then
        echo "NOT APPLIED: $what"
        continue
    fi
    if ! cmake --build --preset gui --target ${tests//,/ } > build/mutation-build.txt 2>&1; then
        echo "DOES NOT COMPILE: $what"
        grep -m 3 'error' build/mutation-build.txt
    elif ctest --preset gui -R "^(${tests//,/|})\$" > build/mutation-test.txt 2>&1; then
        echo "SURVIVES: $what ($tests)"
    else
        echo "noticed: $what"
        grep -E '\(Failed\)|\(Timeout\)|ERROR: |values: |FAIL!|does nothing' build/mutation-test.txt | cut -c1-230 | sort -u | head -8 | sed 's/^/          /'
    fi
    git checkout --quiet -- "$file"
done < "$1"
