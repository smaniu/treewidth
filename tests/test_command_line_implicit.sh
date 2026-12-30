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
# incorrect files in the PACE format
printf 'p tw 3\n1 2\n' >short
printf 'p tw 3 1 1\n1 2\n' >long
printf 'p edge 3 1\n1 2\n' >problem
printf 'p tw -3 1\n1 2\n' >sign
printf 'p tw 99999999999999999999999 0\n' >huge
printf 'p tw 4294967295 0\n' >reserved
printf 'p tw 0 0\n' >nothing
printf 'c twice\np tw 3 1\np tw 3 1\n1 2\n' >repeated
printf 'c no header\n1 2\n' >headless
printf 'c only a comment\n' >only
printf 'p tw 3 3\n1 2\n2 3\n' >fewer
printf 'p tw 3 1\n1 2\n2 3\n' >more
printf 'p tw 3 2\n1 2\n0 3\n' >zero
printf 'p tw 3 2\n1 2\n\nc blank\n3 4\n' >outside
printf 'p tw 3 1\n1 2 1\n' >weighted
printf 'p tw 3 1\n# comment\n1 2\n' >hash
printf '# comment\np tw 3 1\n1 2\n' >mixed
ko 'line 1 is not a PACE header' "$profile" short
ko 'line 1 is not a PACE header' "$profile" long
ko 'line 1 is not a PACE header' "$profile" problem
ko 'line 1 is not a PACE header' "$profile" sign
ko 'line 1 is not a PACE header' "$profile" huge
ko 'too many nodes' "$profile" reserved
ko 'no nodes' "$profile" nothing
ko 'line 3 is a second header' "$profile" repeated
ko 'line 2 comes before the header' "$profile" headless
ko 'no header' "$profile" only
ko 'only 2 of the 3 edges' "$profile" fewer
ko 'line 3 has more edges than the 1 ' "$profile" more
ko 'line 3 has a node that is not between 1 and 3' "$profile" zero
ko 'line 5 has a node' "$profile" outside
ko 'line 2 is not an edge' "$profile" weighted
ko 'line 2 is not an edge' "$profile" hash
ko 'line 2 is not an edge' "$profile" mixed
ko 'line 3 has a node' "$check" zero order

# comments of SNAP
printf '# comment\n1\t2\n2\t3\n#\n3\t4\n4 1\n1 9\n' >snap
ok "$profile" snap 20 snap.order
cmp -s snap.implicit.profile expected || fail "wrong profile with comments"
ok "$check" snap snap.order

# The PACE format: the same graph (9 is now 5) with two isolated nodes, one having
# a loop, and another component
printf 'c comment\np tw 9 8\n1 2\n2 3\n3 4\n4 1\n1 5\n2 1\n7 7\n8 9\n' >pace
printf 'width\tcore_edges\tcore_edges_ratio\tcore_nodes\tcore_nodes_ratio\n0\t6\t1\t7\t0.777778\n1\t4\t0.666667\t4\t0.444444\n2\t0\t0\t0\t0\n' >expected_pace
for stored in 0 1 20; do
  ok "$profile" pace $stored pace.order
  grep -q 'graph: 9 nodes 6 edges' out || fail "PACE read as: $(cat out)"
  cmp -s pace.implicit.profile expected_pace ||
    fail "wrong PACE profile, stored width $stored: $(cat pace.implicit.profile)"
  [ "$(head -n 2 pace.order | sort)" = "$(printf '6\t0\t6\n7\t0\t6')" ] ||
    fail "isolated nodes not in the order: $(cat pace.order)"
  ok "$check" pace pace.order
  grep -q 'upper bound 2, 0 different' out || fail "check says: $(cat out)"
done
printf '10 0 6\n' >beyond
ko 'not in the graph' "$check" --prefix pace beyond
printf '6 0 3\n' >few_pace
ko 'impossible degree or edge count' "$check" --prefix pace few_pace

# A matching attains the initial edge-count lower bound for its non-isolated nodes.
printf 'p tw 5 2\n1 2\n4 5\n' >matching
ok "$profile" matching 20 matching.order
ok "$check" matching matching.order

# no edges at all
printf 'p tw 3 0\n' >edgeless
printf 'width\tcore_edges\tcore_edges_ratio\tcore_nodes\tcore_nodes_ratio\n0\t0\t0\t0\t0\n' >expected_edgeless
for stored in 0 20; do
  ok "$profile" edgeless $stored edgeless.order
  cmp -s edgeless.implicit.profile expected_edgeless ||
    fail "wrong profile without edges: $(cat edgeless.implicit.profile)"
  ok "$check" edgeless edgeless.order
  grep -q '3 eliminations, 0 nodes left, upper bound 0, 0 different' out ||
    fail "check says: $(cat out)"
done

cp graph other
mkdir other.implicit.profile
ko 'cannot write' "$profile" other
ko 'cannot write' "$profile" graph 20 .

# Reject a cut row even when the bytes before it form a complete order.
cp order cut
printf '2 1' >>cut
ko 'is not an elimination' "$check" graph cut
head -n 1 order >prefix
ko 'incomplete order' "$check" graph prefix
ok "$check" --prefix graph prefix
printf '9 1\n5\n' >split
ko 'line 1 ' "$check" graph split
printf '9 1 -1\n' >negative
ko 'line 1 ' "$check" graph negative
printf '9 1 5 1\n' >extra
ko 'line 1 ' "$check" graph extra
printf '9 1 11\n' >impossible
ko 'too many edges' "$check" graph impossible
printf '9 1 0\n' >few
ko 'impossible degree or edge count' "$check" --prefix graph few
printf '9 1 5\n1 2 5\n' >added
ko 'line 2' "$check" --prefix graph added
printf '9 1 5\n1 2 3\n' >removed
ko 'line 2' "$check" --prefix graph removed
printf '9 1 5\r\n' >crlf
ok "$check" --prefix graph crlf
printf '9 1 5' >no_newline
ok "$check" --prefix graph no_newline

# Test aliases before any existing file can be truncated.
cp graph saved
cp order earlier
ko 'different files' "$profile" graph 20 graph
ln graph hardlink || exit 1
ko 'different files' "$profile" graph 20 hardlink
ln -s graph symlink || exit 1
ko 'different files' "$profile" graph 20 symlink
cmp -s graph saved || fail "overwrote the input graph"
ko 'different files' "$profile" graph 20 graph.implicit.profile
cmp -s graph.implicit.profile expected || fail "overwrote the profile"
ko 'different files' "$profile" saved 20 ./saved.implicit.profile
[ ! -e saved.implicit.profile ] || fail "created colliding outputs"
ln -s saved.implicit.profile dangling || exit 1
ko 'dangling link' "$profile" saved 20 dangling
ln -s saved saved.implicit.profile || exit 1
ko 'different files' "$profile" saved 20 order
cmp -s order earlier || fail "overwrote the order"
cmp -s saved graph || fail "overwrote the graph through a symlink"

[ "$failures" -eq 0 ] && echo "all command line tests passed"
[ "$failures" -eq 0 ]
