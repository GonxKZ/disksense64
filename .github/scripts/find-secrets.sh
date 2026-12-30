#!/usr/bin/env bash
# Looks for secrets in the history of this repository: find-secrets.sh [<revision>...]
#
# Without arguments, in all the branches and tags. It needs Docker. It says where each secret is, but not the secret.
# To ignore a false alarm, write its fingerprint in .gitleaksignore without the commit: a pull request also finds it in
# the merge that GitHub makes to test it, and that commit is new every time.
set -euo pipefail

gitleaks=ghcr.io/gitleaks/gitleaks:v8.30.1@sha256:c00b6bd0aeb3071cbcb79009cb16a60dd9e0a7c60e2be9ab65d25e6bc8abbb7f
[ $# -gt 0 ] || set -- --all
# Git does not show what a merge adds unless it is told to compare it with a parent
history=("$@" --diff-merges=first-parent)

# Git says nothing about the commits that a shallow clone does not have
if [ -e .git/shallow ]; then
    echo "This is a shallow clone, without the whole history. To bring the rest: git fetch --unshallow" >&2
    exit 1
fi

# With the attributes of the empty tree, a .gitattributes cannot hide a file from the search
in_container() {
    docker run --rm --env GIT_ATTR_SOURCE=4b825dc642cb6eb9a060e54bf8d69288fbee4904 --volume "$PWD:/repo:ro" "$@"
}

# When git fails, gitleaks finds nothing and ends well. So git goes first through the same history on its own, and has
# to end well and say nothing: after a warning, gitleaks can leave a part unread.
if ! problems="$(in_container --entrypoint sh "$gitleaks" -c 'git -C /repo log -p -U0 "$@" 2>&1 >/dev/null' sh "${history[@]}")" ||
    [ -n "$problems" ]; then
    echo "Git has problems with this history, so part of it could be left unread: $problems" >&2
    exit 1
fi
in_container "$gitleaks" git --no-banner --redact --verbose --log-opts="${history[*]}" /repo
