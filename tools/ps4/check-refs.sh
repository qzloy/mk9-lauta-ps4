#!/usr/bin/env bash
# Lists the reference PS4 ports (tools/ps4/references.txt) that changed since they were last read, with a link
# to the new commits. --update records the current commits as read.
set -euo pipefail
list="$(dirname "$0")/references.txt"
update=0
[ "${1:-}" = "--update" ] && update=1
tmp=$(mktemp)
changed=0
while read -r repo seen _; do
  case "$repo" in ''|'#'*) echo "$repo ${seen:-}" | sed 's/ *$//' >>"$tmp"; continue ;; esac
  head=$(git ls-remote "https://github.com/$repo" HEAD 2>/dev/null | cut -f1)
  if [ -z "$head" ]; then
    echo "?  $repo: not reachable"
    echo "$repo $seen" >>"$tmp"
  elif [ "$head" != "$seen" ]; then
    echo "*  $repo: new commits https://github.com/$repo/compare/${seen:0:12}...${head:0:12}"
    changed=$((changed + 1))
    echo "$repo $([ $update = 1 ] && echo "$head" || echo "$seen")" >>"$tmp"
  else
    echo "   $repo: unchanged"
    echo "$repo $seen" >>"$tmp"
  fi
done <"$list"
[ $update = 1 ] && mv "$tmp" "$list" || rm -f "$tmp"
echo "$changed changed"
