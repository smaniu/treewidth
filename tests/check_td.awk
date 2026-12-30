# Checks that a PACE file (.td) is a tree decomposition of a PACE graph (.gr),
# independently of the code that writes it. Prints the first problem, if any, and
# exits with status 1. Usage: awk -f check_td.awk graph.gr graph.td

function wrong(message) {
  if (!failed) print FILENAME ", line " FNR ": " message
  failed = 1
  exit 1
}
function number(text) { return text ~ /^[0-9]+$/ }
function root(b) { while (up[b] != b) b = up[b]; return b }

FNR == 1 { file++ }
/^c/ { next }
/^$/ { wrong("empty line") }

file == 1 && $1 == "p" {
  if (header++ || NF != 4 || $2 != "tw") wrong("bad p line")
  nodes = $3
  records = $4
  next
}
file == 1 {
  if (!header || NF != 2 || $1 < 1 || $2 < 1 || $1 > nodes || $2 > nodes)
    wrong("bad edge of the graph")
  from[++read] = $1
  to[read] = $2
  next
}

$1 == "s" {
  if (solution++ || NF != 5 || $2 != "td" || $5 != nodes) wrong("bad s line")
  bags = $3
  largest = $4
  next
}
!solution { wrong("no s line") }
$1 == "b" {
  if (tree_edges || !number($2) || $2 < 1 || $2 > bags || ($2 in up)) wrong("bad bag")
  up[$2] = $2
  if (NF - 2 > seen_largest) seen_largest = NF - 2
  for (i = 3; i <= NF; i++) {
    if (!number($i) || $i < 1 || $i > nodes || (($2, $i) in inside)) wrong("bad vertex")
    inside[$2, $i] = 1
    list[$2] = list[$2] " " $i
    count[$i]++
  }
  number_bags++
  next
}
{
  if (number_bags != bags || NF != 2 || !($1 in up) || !($2 in up) || $1 + 0 >= $2 + 0)
    wrong("bad edge of the tree")
  a = root($1)
  b = root($2)
  if (a == b) wrong("cycle in the tree")
  up[a] = b
  tree_edges++
  # In a tree, the bags of a vertex are connected if they have one edge less
  # than there are bags
  n = split(list[$1], vertices, " ")
  for (i = 1; i <= n; i++) if (($2, vertices[i]) in inside) shared[vertices[i]]++
}

END {
  if (failed) exit 1
  if (!header || read != records) wrong("wrong number of edges in the graph")
  if (!solution || number_bags != bags) wrong("wrong number of bags")
  if (tree_edges != bags - 1) wrong("the tree is not connected")
  if (seen_largest != largest) wrong("the largest bag has " seen_largest " vertices")
  for (v = 1; v <= nodes; v++) {
    if (!count[v]) wrong("vertex " v " is in no bag")
    if (shared[v] != count[v] - 1) wrong("the bags of vertex " v " are not connected")
  }
  for (b = 1; b <= bags; b++) {
    n = split(list[b], vertices, " ")
    for (i = 1; i <= n; i++) for (j = 1; j <= n; j++) covered[vertices[i], vertices[j]] = 1
  }
  for (e = 1; e <= read; e++)
    if (!((from[e], to[e]) in covered)) wrong("edge " from[e] " " to[e] " is in no bag")
}
