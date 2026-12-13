#!/bin/bash
# Never forward commands or private output to the Actions log.
set -euo pipefail
umask 077
phase=${1:-}
case "$phase" in
  Stage-inputs|i960|SCSP|Clang-link|Metal|Package-check) ;;
  *) printf 'Invalid-stage exit=64\n'; exit 64 ;;
esac
shift
set +e
"$@" >/dev/null 2>&1
status=$?
set -e
printf '%s exit=%d\n' "$phase" "$status"
exit "$status"
