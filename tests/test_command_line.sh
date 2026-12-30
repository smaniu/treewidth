#!/bin/sh
# Runs treedecomp on correct and incorrect input, and checks its exit status,
# its messages and the files it writes. Usage: test_command_line.sh <treedecomp>

case $1 in /*) exe=$1 ;; *) exe=$PWD/$1 ;; esac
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
printf '# comment\n1 2\n' >comment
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
  ko 'line 1 ' $mode comment
  ko 'line 3 ' $mode middle
  ko 'line 2 ' $mode half
  ko 'line 1 ' $mode weights
  ko 'line 1 ' $mode commas
  ko 'line 2 ' $mode negative
  ko 'line 2 ' $mode overflow
  ko 'line 3 ' $mode dash
done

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

[ "$failures" -eq 0 ] && echo "all command line tests passed"
[ "$failures" -eq 0 ]
