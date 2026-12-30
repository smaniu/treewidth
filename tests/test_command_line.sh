#!/bin/sh
# Runs treedecomp on correct and incorrect input, and checks its exit status,
# its messages and the files it writes.
# Usage: test_command_line.sh <treedecomp> <check_td.awk>

absolute() { case $1 in /*) echo "$1" ;; *) echo "$PWD/$1" ;; esac; }
exe=$(absolute "$1")
check_td=$(absolute "$2")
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
  "$exe" "$@" >out 2>err || fail "exit status $? for: $*"
  [ -s err ] && fail "message for: $* -- $(cat err)"
}

# expects a failure (status 1, not a crash) and a message containing $1
ko() {
  message=$1
  shift
  "$exe" "$@" >out 2>err
  status=$?
  [ "$status" -eq 1 ] || fail "exit status $status instead of 1 for: $*"
  grep -q "$message" err || fail "no \"$message\" for: $* -- $(cat err)"
}

printf '1\t2\n2\t3\n3\t1\n3\t4\n' >graph
for method in 0 1 2 3; do
  ok --upper graph $method
  [ "$(head -n 1 graph.$method.0.dec)" = 2 ] || fail "wrong bound, method $method"
  [ -s graph.$method.0.stat ] || fail "no .stat, method $method"
  ok --upper graph $method 1
  ok --profile graph $method
  [ "$(tail -n 1 graph.$method.profile | cut -f 1,2,4)" = "$(printf '2\t0\t0')" ] ||
    fail "wrong profile, method $method"
done
for lb in 0 1 2; do
  for meta in 0 1 2; do
    ok --lower graph $lb $meta
    [ -s graph.$meta.$lb..lb ] || fail "no .lb for $lb $meta"
  done
done

# spaces, blank lines, line ends of Windows, no line end at the end of the file
printf ' 1  2 \r\n\n2\t3\r\n3 1\n3 3\n3 4' >spaces
ok --upper spaces
grep -q 'graph: 4 nodes 4 edges' out || fail "spaces read as: $(cat out)"

ko usage
ko usage --upper
ko usage --unknown graph
for mode in --upper --lower --profile; do
  for value in 4 -1 fill 1x ''; do
    ko 'has to be' $mode graph "$value"
  done
  ko 'cannot open' $mode missing
done
ko 'has to be' --lower graph 0 3
ko 'has to be' --upper graph 0 -3
ko 'has to be' --upper graph 0 all

: >empty
printf '1 1\n' >loop
printf '1 2 # comment\n' >comment
printf '# only a comment\n' >hashes
printf '1 2\nc comment\n' >late
printf '1 2\n2 3\nx y\n4 5\n' >middle
printf '1 2\n3\n' >half
printf '1 2 7\n2 3 7\n3 4 7\n4 1 7\n' >weights
printf '1,2\n2,3\n' >commas
printf '1 2\n-1 2\n' >negative
printf '1 2\n2 99999999999999999999999' >overflow
printf '1 2\n2 3\n-' >dash
for mode in --upper --lower --profile; do
  ko 'no edges' $mode empty
  ko 'no edges' $mode loop
  ko 'no edges' $mode hashes
  ko 'line 2 ' $mode late
  ko 'line 1 ' $mode comment
  ko 'line 3 ' $mode middle
  ko 'line 2 ' $mode half
  ko 'line 1 ' $mode weights
  ko 'line 1 ' $mode commas
  ko 'line 2 ' $mode negative
  ko 'line 2 ' $mode overflow
  ko 'line 3 ' $mode dash
done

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
for mode in --upper --lower --profile; do
  ko 'line 1 is not a PACE header' $mode short
  ko 'line 1 is not a PACE header' $mode long
  ko 'line 1 is not a PACE header' $mode problem
  ko 'line 1 is not a PACE header' $mode sign
  ko 'line 1 is not a PACE header' $mode huge
  ko 'too many nodes' $mode reserved
  ko 'no nodes' $mode nothing
  ko 'line 3 is a second header' $mode repeated
  ko 'line 2 comes before the header' $mode headless
  ko 'no header' $mode only
  ko 'only 2 of the 3 edges' $mode fewer
  ko 'line 3 has more edges than the 1 ' $mode more
  ko 'line 3 has a node that is not between 1 and 3' $mode zero
  ko 'line 5 has a node' $mode outside
  ko 'line 2 is not an edge' $mode weighted
  ko 'line 2 is not an edge' $mode hash
  ko 'line 2 is not an edge' $mode mixed
done

# comments of SNAP, and node 0
printf '# Nodes: 4 Edges: 4\r\n  # FromNodeId\tToNodeId\n0\t1\n1\t2\n# middle\n2\t0\n2\t30\n' >snap
ok --upper snap
grep -q 'graph: 4 nodes 4 edges' out || fail "comments read as: $(cat out)"
grep -q 'upper bound 2' out || fail "wrong bound with comments: $(cat out)"

# Use the README's edge-list conversion to match the vertex IDs in the .td file.
check_plain() {
  awk '
    function vertex(id) {
      sub(/^0+/, "", id)
      if (id == "") id = "0"
      return (id in number) ? number[id] : id
    }
    FNR == NR { if ($1 == "c") number[$5] = $3; if ($1 == "s") n = $5; next }
    { sub(/\r$/, "") }
    /^[ \t]*#/ || NF == 0 { next }
    { a = vertex($1)
      b = vertex($2)
      if (a != b) edge[++m] = a " " b }
    END { print "p tw", n, m; for (i = 1; i <= m; i++) print edge[i] }
  ' "$2" "$1" >numbered.gr || fail "cannot renumber $1"
  awk -f "$check_td" numbered.gr "$2" >out || fail "$2: $(cat out)"
}

printf '00 01\r\n\r\n01 30\r\n030 30\n' >padded
ok --upper --td padded
check_plain padded padded.0.0.td
printf 'p tw 3 2\n1 2\n2 3\n' >expected.gr
cmp -s numbered.gr expected.gr || fail "wrong IDs for padded input: $(cat numbered.gr)"

# With isolates on both sides of the edge in ID order, methods 1 and 3
# can reach their first positive degree after removing only some isolates.
printf 'p tw 5 1\n2 3\n' >mixed-isolates
for method in 0 1 2 3; do
  ok --profile mixed-isolates "$method"
  case $method in
    0|2) remaining=2 ;;
    1) remaining=4 ;;
    3) remaining=3 ;;
  esac
  [ "$(sed -n 2p mixed-isolates.$method.profile | cut -f 1,4)" = "$(printf '0\t%s' "$remaining")" ] ||
    fail "unexpected width 0 core for method $method"
done

# The PACE format. Vertices 5, 6 and 7 are isolated. Vertex 7 has only a loop.
printf 'c triangle with a leaf\nc\np tw 9 8\n1 2\n2 3\nc middle\n3 1\n3 4\n4 3\n7 7\n1 2\n8 9\n' >pace
printf 'p tw 3 0\n' >edgeless
printf 'p tw 1 0\n' >single
printf 'p tw 2 2\n1 1\n2 2\n' >loops
# without isolated nodes, the result is the one of the list of edges
printf 'p tw 4 4\r\n1 2\r\n2 3\r\n3 1\r\n3 4' >connected
for method in 0 1 2 3; do
  for partial in 0 1; do
    for file in pace edgeless single loops connected; do
      ok --upper --td $file $method $partial
      awk -f "$check_td" $file.$method.$partial.td >/dev/null 2>&1 &&
        fail "the checker accepts a file alone"
      tr -d '\r' <$file >$file.gr
      awk -f "$check_td" $file.gr $file.$method.$partial.td >out ||
        fail "$(cat out)"
      [ ! -e $file.$method.$partial.dec ] || fail "--td also wrote a .dec"
      grep -qi nan $file.$method.$partial.stat && fail "nan in $file .stat"
    done
    ok --upper --td snap $method $partial
    check_plain snap snap.$method.$partial.td
    ok --upper --td graph $method $partial
    grep -q '^c' graph.$method.$partial.td && fail "useless comments"
    check_plain graph graph.$method.$partial.td
    ok --upper connected $method $partial
    cmp -s connected.$method.$partial.dec graph.$method.$partial.dec ||
      fail "connected and graph differ, method $method $partial"
  done
  ok --profile connected $method
  cmp -s connected.$method.profile graph.$method.profile || fail "different profiles"
  ok --profile pace $method
  # methods 0 and 2 always start with the isolated nodes, the others may not
  case $method in
    0|2) first=$(printf '0\t5\t1\t6\t0.666667') ;;
    *) first=$(printf '0\t5\t1\t9\t1') ;;
  esac
  [ "$(sed -n 2p pace.$method.profile | cut -f 1-5)" = "$first" ] ||
    fail "wrong profile with isolated nodes: $(cat pace.$method.profile)"
  for file in edgeless loops; do
    ok --profile $file $method
    [ "$(tail -n +2 $file.$method.profile | cut -f 1-6)" = "$(printf '0\t0\t0\t0\t0\t1')" ] ||
      fail "wrong profile without edges: $(cat $file.$method.profile)"
  done
done
[ "$(head -n 1 pace.0.0.td)" = 's td 8 3 9' ] || fail "header: $(head -n 1 pace.0.0.td)"
grep -q '^c vertex 1 is 0$' snap.0.0.td || fail "no original node in the comments"
grep -q '^c vertex 4 is 30$' snap.0.0.td || fail "no original node in the comments"
for lb in 0 1 2; do
  for meta in 0 1 2; do
    ok --lower pace $lb $meta
    grep -q 'graph: 9 nodes 5 edges' out || fail "PACE read as: $(cat out)"
    grep -q 'lower bound 2$' out || fail "wrong bound for pace $lb $meta: $(cat out)"
    for file in edgeless single; do
      ok --lower $file $lb $meta
      grep -q 'lower bound 0$' out || fail "wrong bound for $file: $(cat out)"
    done
  done
done
ok --upper edgeless
[ "$(head -n 2 edgeless.0.0.dec | tr '\n' ' ')" = '0 3 ' ] || fail "$(cat edgeless.0.0.dec)"

# the checker itself has to refuse wrong decompositions
refuse() {
  printf "$2" >wrong.td
  awk -f "$check_td" path.gr wrong.td >out && fail "checker accepts: $1"
  grep -q "$1" out || fail "checker says $(cat out) instead of $1"
}
printf 'p tw 3 2\n1 2\n2 3\n' >path.gr
refuse 'in no bag' 's td 1 2 3\nb 1 1 2\n'
refuse 'edge 2 3' 's td 2 2 3\nb 1 1 2\nb 2 3\n1 2\n'
refuse 'not connected' 's td 2 2 3\nb 1 1 2\nb 2 2 3\n'
refuse 'vertex 2 are not connected' 's td 3 2 3\nb 1 1 2\nb 2 1\nb 3 2 3\n1 2\n2 3\n'
refuse 'cycle' 's td 2 2 3\nb 1 1 2\nb 2 2 3\n1 2\n1 2\n'
refuse 'largest bag' 's td 2 3 3\nb 1 1 2\nb 2 2 3\n1 2\n'

# a directory in place of an output file: it cannot be opened, even by root
for name in dec stat; do
  cp graph out_$name
  mkdir out_$name.0.0.$name
  ko 'cannot write' --upper out_$name
done
cp graph out_other
mkdir out_other.0.0..lb out_other.0.profile
ko 'cannot write' --lower out_other
ko 'cannot write' --profile out_other
# a full disk, where the system can simulate it
if [ -c /dev/full ]; then
  for output in full.0.0.dec full.0.0.stat full.0.0..lb full.0.profile; do
    rm -f full full.*
    cp graph full
    ln -s /dev/full $output
    case $output in
      *.lb) ko 'cannot write' --lower full ;;
      *.profile) ko 'cannot write' --profile full ;;
      *) ko 'cannot write' --upper full ;;
    esac
  done
fi

ko usage --upper graph 0 0 extra
ko usage --upper --td graph 0 0 extra
ko 'has to be' --upper graph --td
ko usage --lower graph 0 0 extra
ko usage --profile graph 0 extra
for mode in upper lower profile; do
  cp graph "source-$mode"
  case $mode in
    upper) suffix=0.0.dec ;;
    lower) suffix=0.0..lb ;;
    profile) suffix=0.profile ;;
  esac
  ln "source-$mode" "source-$mode.$suffix" || exit 1
  ko 'different files' "--$mode" "source-$mode"
  cmp -s graph "source-$mode" || fail "$mode overwrote the graph"
done
cp graph pair
printf 'earlier report\n' >pair.0.0.stat
ln -s pair.0.0.stat pair.0.0.dec || exit 1
ko 'different files' --upper pair
grep -q 'earlier report' pair.0.0.stat || fail "truncated the first output"

cp graph source-td
ln source-td source-td.0.0.td || exit 1
ko 'different files' --upper --td source-td
cmp -s graph source-td || fail "--td overwrote the graph"
rm source-td.0.0.td
mkdir source-td.0.0.td
ko 'cannot write' --upper --td source-td
if [ -c /dev/full ]; then
  rm -f full full.*
  cp graph full
  ln -s /dev/full full.0.0.td
  ko 'cannot write' --upper --td full
fi

[ "$failures" -eq 0 ] && echo "all command line tests passed"
[ "$failures" -eq 0 ]
