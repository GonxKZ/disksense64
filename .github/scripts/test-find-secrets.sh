#!/usr/bin/env bash
# Runs find-secrets.sh on small repositories with a made-up token, and checks how it ends in each one.
#
# A search that skips a part of the history says the same as one that finds no secrets. Without this, nobody would notice
# that a new version of gitleaks has started to do it. The token is different every time, and it only exists in a
# temporary folder.
set -euo pipefail

search="$(cd "$(dirname "$0")" && pwd)/find-secrets.sh"
folder="$(mktemp --directory)"
trap 'rm -rf "$folder"' EXIT
token="ghp_$(openssl rand -hex 18)"
failed=0
export GIT_CONFIG_GLOBAL=/dev/null # so that it is the same for everybody

# save <file> <text>: in a commit of its own
save() {
    echo "$2" > "$1"
    git add .
    git commit --quiet --message "Add $1"
}

# create <repository>: with two commits, and enters it
create() {
    git init --quiet --initial-branch=master "$folder/$1"
    cd "$folder/$1"
    git config user.name test
    git config user.email test
    save one.txt one
    save two.txt two
}

# expect <exit code> <text> [<revision>...]: how the search ends in this repository, and what it says
expect() {
    local code=0 said
    said="$("$search" "${@:3}" 2>&1)" || code=$?
    if [ "$code" -ne "$1" ] || [[ $said != *"$2"* ]] || [[ $said == *"$token"* ]]; then
        printf '%s\n' "--- ${PWD##*/} ${*:3}: it ends with $code, and says:" "$said" >&2
        failed=1
    fi
}

create removed-in-another-branch
git checkout --quiet -b other
save conf.txt "key = $token"
git rm --quiet conf.txt
git commit --quiet --message "Remove conf.txt"
git checkout --quiet master
expect 1 conf.txt
expect 0 "no leaks found" HEAD

git clone --quiet --depth 1 --branch other "file://$folder/removed-in-another-branch" "$folder/shallow-clone"
cd "$folder/shallow-clone"
expect 1 "shallow clone"

create only-in-a-merge
git checkout --quiet -b other HEAD~1
save three.txt three
git checkout --quiet master
git merge --quiet --message "Merge other" other
echo "key = $token" > conf.txt
git add .
git commit --quiet --amend --no-edit
expect 1 conf.txt

create hidden-by-attributes
echo '*.txt -diff' > .gitattributes
save conf.txt "key = $token"
expect 1 conf.txt

create missing-object
object="$(git rev-parse HEAD:one.txt)"
rm --force ".git/objects/${object:0:2}/${object:2}"
expect 1 "unable to read $object"

exit "$failed"
