#!/bin/sh
# Runs profile_implicit and check_order on correct and incorrect input.
# Usage: test_command_line_implicit.sh <profile_implicit> <check_order>

absolute() { case $1 in /*) echo "$1" ;; *) echo "$PWD/$1" ;; esac; }
profile=$(absolute "$1")
check=$(absolute "$2")
dir=$(mktemp -d) || exit 1
trap 'rm -rf "$dir"' EXIT
cd "$dir" || exit 1
failures=0

fail() {
  echo "FAILED: $*"
  failures=$((failures+1))
}

# expects success
ok() {
  "$@" >out 2>err || fail "exit status $? for: $*"
  [ -s err ] && fail "message for: $* -- $(cat err)"
}

# expects a failure (status 1, not a crash) and a message containing $1
ko() {
  message=$1
  shift
  "$@" >out 2>err
  status=$?
  [ "$status" -eq 1 ] || fail "exit status $status instead of 1 for: $*"
  grep -q "$message" err || fail "no \"$message\" for: $* -- $(cat err)"
}

# a square, a pendant node, a repeated edge and a loop
printf '1\t2\n2\t3\n3\t4\n4 1\n1 9\n2 1\n9 9\n' >graph
printf 'width\tcore_edges\tcore_edges_ratio\tcore_nodes\tcore_nodes_ratio\n0\t5\t1\t5\t1\n1\t4\t0.8\t4\t0.8\n2\t0\t0\t0\t0\n' >expected
for stored in 0 1 20; do
  ok "$profile" graph $stored order
  cmp -s graph.implicit.profile expected ||
    fail "wrong profile, stored width $stored: $(cat graph.implicit.profile)"
  ok "$check" graph order
  grep -q ', 0 different' out || fail "check says: $(cat out)"
done
ok "$profile" graph

# a wrong degree, a repeated node, an unknown one, and other contents
sed '1s/	1	/	2	/' order >wrong
ko 'degree 2 instead of 1' "$check" graph wrong
sed -n '1p;1p' order >twice
ko 'line 2' "$check" graph twice
printf '5\t1\t5\n' >unknown
ko 'not in the graph' "$check" graph unknown
printf 'x\n' >text
ko 'line 1 ' "$check" graph text
: >empty
ko 'line 1 ' "$check" graph empty

ko usage "$profile"
ko usage "$check" graph
ko 'has to be' "$profile" graph -1
ko 'has to be' "$profile" graph all
ko 'cannot open' "$profile" missing
ko 'cannot open' "$check" graph missing
ko 'no edges' "$profile" empty
printf '1 2\nx y\n' >middle
ko 'line 2 ' "$profile" middle
ko 'line 2 ' "$check" middle order
cp graph other
mkdir other.implicit.profile
ko 'cannot write' "$profile" other
ko 'cannot write' "$profile" graph 20 .

[ "$failures" -eq 0 ] && echo "all command line tests passed"
[ "$failures" -eq 0 ]
