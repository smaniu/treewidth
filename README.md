[![Linux](https://github.com/smaniu/treewidth/actions/workflows/ci-linux.yml/badge.svg)](https://github.com/smaniu/treewidth/actions/workflows/ci-linux.yml)
[![macOS](https://github.com/smaniu/treewidth/actions/workflows/ci-macos.yml/badge.svg)](https://github.com/smaniu/treewidth/actions/workflows/ci-macos.yml)
[![MIT licensed](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

# Treewidth bounds and partial decompositions

`treedecomp` computes lower and upper bounds on the treewidth of an undirected
graph. It can also write a tree decomposition or report how much of the graph
remains at a given width. If the lower and upper bounds agree, the treewidth is exact.

The algorithms follow Bodlaender and Koster's surveys of [upper bounds][1]
and [lower bounds][2]. We first used this code for our [ICDT 2019 study][3].

The [v1.0.0 snapshot][35] preserves the code from that study with fixes
and optimizations through December 2020. Version **2.0.0** adds partial
decomposition profiles, support for large graphs and the PACE formats.
The [results below](#results) include a new set of experiments.

## Build and test

You need a C++17 compiler, CMake 3.20 or later, and Boost headers version
1.81 or later. We use Boost's flat hash map. CMake looks for the headers
with `find_package(Boost)`. The package is `libboost-dev` on Debian and
Ubuntu and `boost` on Homebrew. Check the version supplied by your distribution.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The build produces `treedecomp`, `profile_implicit` and `check_order` in
`build/`. To skip the tests, pass `-DTREEWIDTH_BUILD_TESTS=OFF` to CMake
when configuring the build.

## A small example

The graph below is a triangle with one leaf. Run these commands from the
repository root. They write the input and results to a temporary directory.

```sh
demo=$(mktemp -d)
graph="$demo/graph.tsv"
printf '1 2\n2 3\n3 1\n3 4\n' > "$graph"
build/treedecomp --lower "$graph" 1
build/treedecomp --upper "$graph"
build/treedecomp --profile "$graph"
cat "$graph.0.profile"
```

Both bounds are 2. At width 1 the algorithm removes vertex 4 and leaves
the triangle. At width 2 it can remove the whole graph.

## Input and commands

All three programs read the two formats below and tell them apart by the
first line that is not blank. Neither format allows weights or extra columns.
In both, spaces or tabs separate the numbers, repeated edges count once, and
self-loops are ignored.

**Edge lists.** Give one edge per line as two non-negative integer vertex
IDs, in either order. IDs can start at 0 and leave gaps. Lines that start
with `#` are comments, so files from [SNAP][10] can be used as they are if
they have two columns. Blank lines are ignored. The file must contain at
least one edge between distinct vertices. A vertex that appears in no such
edge is not part of the graph.

```sh
printf '# FromNodeId ToNodeId\n0 1\n1 2\n2 0\n2 30\n' > "$demo/snap.txt"
build/treedecomp --upper "$demo/snap.txt"
```

**PACE graphs.** The [PACE treewidth format][33] starts with a header
`p tw n m`, where `n` is the number of vertices and `m` the number of edge
lines. Lines that start with `c` are comments, including before the header.
Vertex IDs go from 1 to `n`. The number of edge lines must match `m`,
counting self-loops and repeated edges. The header must declare at least
one vertex, but the graph can have no edges.

```sh
printf 'c a triangle, a leaf and an isolated vertex\np tw 5 4\n1 2\n2 3\n3 1\n3 4\n' > "$demo/graph.gr"
build/treedecomp --upper "$demo/graph.gr"
```

Only the PACE format can declare isolated vertices. An isolated vertex
does not raise the treewidth of a graph that has edges, but a valid
decomposition must still have a bag that contains it. The programs keep
these vertices in the counts, the profiles and the decompositions. A graph
with vertices but no edges has treewidth 0.

```text
build/treedecomp --upper [--td] graph [method [partial_degree]]
build/treedecomp --lower graph [lb [meta]]
build/treedecomp --profile graph [method]
```

Here `graph` is the path to the input file. Optional arguments default to 0.
The programs write files next to the input and replace earlier outputs with
the same names. Use a separate path for each file. The programs return 0
on success and 1 on error.

### Upper bounds

Eliminating a vertex joins any two of its neighbours that are not already
adjacent, then removes the vertex. The new edges are called *fill edges*.
For a full elimination order, the largest degree at removal is an upper
bound on treewidth.

| `method` | How the order is chosen |
|---|---|
| 0 | Choose a vertex of minimum degree. |
| 1 | Choose a vertex whose removal adds the fewest fill edges. |
| 2 | Minimize the sum of the degree and the number of fill edges. |
| 3 | Reverse a maximum cardinality search order. |

`--upper` builds a full decomposition when `partial_degree` is 0 or omitted.
A positive value stops the run just before the first chosen vertex whose
degree exceeds the limit. Other vertices of smaller degree may remain
with methods 1–3. The remaining vertices go in one bag, so the reported
bound can exceed the limit.

`graph.method.partial_degree.dec` starts with the width of the decomposition
and the number of bags, on separate lines. Each bag has the following fields,
one per line.

```text
bag ID
number of graph vertices in the bag
vertex IDs
parent bag ID
number of children
child bag IDs (this line is omitted if there are no children)
```

The root is its own parent. Lists of IDs are tab-separated.

With `--td`, the program writes `graph.method.partial_degree.td` in the
[PACE format for decompositions][33] instead of the `.dec` file. The option
goes just before the graph. You can check the result with
[`td-validate`][34], an independent program from the PACE challenge.

```sh
build/treedecomp --upper --td "$demo/graph.gr"
cat "$demo/graph.gr.0.0.td"
git clone https://github.com/holgerdell/td-validate "$demo/td-validate"
make -C "$demo/td-validate"
"$demo/td-validate/td-validate" "$demo/graph.gr" "$demo/graph.gr.0.0.td"
```

The last command prints `valid`. The line `s td 4 3 5` in the `.td` file
gives the number of bags, the size of the largest bag (the width plus one)
and the number of vertices. The lines that start with `b` list the bags.
The remaining lines are the edges of the tree.

This format numbers vertices from 1 to `n`. For PACE input the numbers are
the original IDs. For an edge list, they follow the increasing order of the
IDs. If this changes any ID, comments such as `c vertex 1 is 0` at the top
of the file give the original ID of each number. The checker needs the same
numbering in both files. This example strips leading zeros before looking
up each ID, so `00` and `0` refer to the same vertex.

```sh
build/treedecomp --upper --td "$demo/snap.txt"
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
' "$demo/snap.txt.0.0.td" "$demo/snap.txt" > "$demo/snap.gr"
"$demo/td-validate/td-validate" "$demo/snap.gr" "$demo/snap.txt.0.0.td"
```

The first line of `graph.method.partial_degree.stat` gives the upper bound,
the time spent on elimination and the time spent building the tree, in
seconds. Subsequent lines give the width reached, the remaining vertex and
edge counts, and each count divided by its original value. The last line
describes the final bag. If the graph has no edges, every vertex is
eliminated and the counts are 0.

### Lower bounds

| `lb` | Estimator | `meta` | Additional heuristic |
|---|---|---|---|
| 0 | MMD (degeneracy) | 0 | None |
| 1 | MMD+ (edge contraction) | 1 | LBN |
| 2 | Delta2D | 2 | LBN+ |

Choose the estimator and the additional heuristic independently. For
example, `--lower graph.tsv 1` runs MMD+ on its own. The output file
`graph.tsv.0.1..lb` contains the bound and the running time in seconds.
The filename pattern is `graph.meta.lb..lb`, including the double dot.

### Profiles

`--profile` follows one elimination order and records the graph left at
each width. We call this graph the *core* and the eliminated vertices the
*fringe*. For each width, the core includes fill edges, so it can have more
edges than the original graph.

The tab-separated file `graph.method.profile` records each change in
the core. Read the last row whose `width` is at most the threshold of
interest. The last row gives the upper bound and an empty core.

The width 0 row shows what remains just before the first elimination
of a vertex with positive degree. By then, methods 0 and 2 have removed
all isolated vertices. Methods 1 and 3 may have removed none, some or all
of them, depending on the order. A graph without edges has a single row,
with an empty core at width 0.

| Column | Meaning |
|---|---|
| `width` | Largest degree at elimination so far |
| `core_edges`, `core_nodes` | Edges and vertices in the core |
| `core_edges_ratio`, `core_nodes_ratio` | Each count divided by its original value |
| `fringe_height` | Height of the elimination forest in vertices, an upper bound on the tree-depth of the fringe |
| `fringe_components`, `largest_component` | Number of connected components in the fringe and the vertex count of the largest |

For the last row the program treats each remaining component as a chain.
This can overestimate the height. The summary on screen gives the width
with the fewest core edges among all nonempty cores. The dataset uses a
shorter range of widths for its summary.

### Large graphs

Storing all the fill edges can exhaust memory. For minimum degree,
`profile_implicit` can represent the cliques they form without storing
every edge. Try it on the example above in the same shell.

```sh
build/profile_implicit "$graph" 20 "$demo/graph.order"
build/check_order "$graph" "$demo/graph.order"
```

The syntax is `build/profile_implicit graph [stored_width [order_file]]`.
The program stores fill edges explicitly up to `stored_width` (default 20).
Increasing this value can save time at the cost of more memory. The file
`graph.implicit.profile` contains the first five columns of a regular
profile. The two programs can break ties differently, so their profiles
can differ above width 2.

The optional order file gives the vertex ID, its degree and the number
of core edges just before each elimination. Isolated vertices come first
with degree 0. Vertices left in the final bag have no row.
`check_order` recomputes the degrees from the graph and
the order by a separate algorithm. It checks that the remaining vertices
fit in the final bag. To check a partial order, use
`build/check_order --prefix "$graph" "$demo/graph.order"`. The checker can rule
out some impossible edge counts. It does not recompute the counts or
certify that each chosen vertex had minimum degree.

## Results

The figures below compare this code with published bounds on 11,901 graph
instances. We kept the largest lower bound and the smallest upper bound
for each graph. They agree in 10,749 cases. Six graphs have only an upper
bound. Some entries describe different encodings or preprocessing stages
of the same data.

The companion dataset prepared for Zenodo also includes runs of
[`goatd`][32]. These tighten 352 upper bounds and bring the number of
exact values to 10,761. The file `solver-results.csv` gives the separate
results and time budgets for the 837 graphs we tried with both programs.

We used several versions of this code and varied the vertex order to
break ties. A single run with the default settings may give a different
bound.

### Bounds by application area

![Intervals for graphs with at least 1,000 vertices in twelve groups, plotted against vertex count](figures/bounds.svg)

Each bar spans the two bounds for one graph with at least 1,000 vertices.
The dashed line marks width 66, the largest integer `k` for which
`2^k ≤ 10^20`. This is the [klam value][26] for `2^k`. The cost of a
particular dynamic program also depends on the problem and the graph size.

### Partial decomposition results

![Core edge counts relative to the original graph at selected widths. Blue lines show medians.](figures/cores.svg)

Each grey line follows one largest connected component with at least 1,000
vertices. The blue line is the median at each sampled width. The vertical
scale is logarithmic above 1. In the power grids most edges disappear at
low widths. In the circuits, the fill edges often outnumber the edges removed.

![Core edge counts by width for ten ICDT graphs](figures/hardest.svg)

Each dot marks the largest core edge count over all positive width
thresholds. Between thresholds, individual eliminations can briefly leave
more edges. LiveJournal starts with 34,681,189 edges. At width 609,157
its core has 306,180,632,471 edges, about 8,828 times as many.

The original `profile_implicit` runs each used one thread. Other jobs ran
on the same machine at the time.

| Graph | `stored_width` | Elapsed time | Memory |
|---|---:|---:|---:|
| DBpedia | 100 | 1 h 40 min | 8 GB |
| LiveJournal | 20 | 3 h 51 min | 2 GB |

### Comparisons with earlier studies

![Bounds from ICDT 2019 and this study on the 23 graphs where our runs improved a bound](figures/bounds2019.svg)

Our runs improve at least one published bound on 23 of the 25 [ICDT 2019
graphs][3]. The dots mark those improvements. For the two other graphs,
we retain the 2019 bounds for the California road network and the exact
treewidth of the US power grid, 17, from the [Parameter Report][7].

![Improved bounds compared with the SAT, power grid and network studies](figures/others.svg)

The two comparison figures cover 353 distinct entries. Some occur in more
than one panel. In the top panels, each point compares a bound from
[Mateescu][9] or [Zhang][8] with ours. The bottom panels show our upper
bounds as percentages of those in [Liao et al.][29], [Adcock et al.][28]
and the [Parameter Report][7].

The studies sometimes use different inputs. For example, one study may
use a whole network and another its largest component. Preprocessing a
SAT formula can also change the graph substantially. A single clause in
the original AProVE09-01 formula contains 26,783 variables. Its primal
graph therefore has treewidth at least 26,782. After unit propagation
we get an upper bound of 364.

[Mateescu][9] does not specify how the input reader handled unit clauses.
On a sample of 36 formulas, applying unit propagation during input reproduced
all 36 reported lower bounds. Using the full graphs reproduced 22.

## Data sources

The [2019 archive][6] supplies 20 of the original graphs. We used
[SNAP][10] for CitHeph, Enron, Gnutella and the full Pennsylvania road
network, and the [Parameter Report collection][7] for the [US power grid][25].

| Graphs | Sources |
|---|---|
| Relational databases | 20 [BIRD][11] databases, [Chinook][12], [Northwind][13] and [Sakila][14] |
| Version histories | Commits and parent links from 20 projects including [Linux](https://github.com/torvalds/linux), [Rust](https://github.com/rust-lang/rust) and [Git](https://github.com/git/git) |
| Circuits | [EPFL][15], [ITC’99][16] and ISCAS’85 via [VTR][17] |
| SAT formulas | [SATLIB][18] and [SAT Competition 2009][31] instances from [Mateescu][9] and the [Global Benchmark Database][27] |
| Control flow | [SQLite](https://www.sqlite.org/) 3.50.4 and [Lua](https://www.lua.org/) 5.4.7 compiled with GCC |
| Power grids | [MATPOWER][19] and [Zhang][8] |
| Molecules and proteins | NCI1 and PROTEINS from [TUDataset][20] |
| Ontologies | [Gene Ontology][21], [Human Phenotype Ontology][22] and [Disease Ontology][23] |
| Provider networks | [Internet Topology Zoo][24] |
| Package dependencies | Ubuntu 24.04, main and universe |
| Roads | [SNAP][10] and the [9th DIMACS Challenge][30] |
| Other networks | [SNAP][10] and the [Parameter Report][7] |

## Contributors

[Silviu Maniu][4] implemented the upper and lower bounds.
[Suraj Sanjay Jog][5] implemented the meta-heuristics for lower bounds.

## Use of AI

We used Claude (Anthropic) and Codex (OpenAI) to optimize the code, prepare the datasets, and run the experiments.

## License

The source code is available under the [MIT license](LICENSE).
The datasets have their own terms.

[1]: <https://doi.org/10.1016/j.ic.2009.03.008> "H. L. Bodlaender, A. M. C. A. Koster. Treewidth Computations I. Upper Bounds. Information and Computation 208(3) 2010"
[2]: <https://doi.org/10.1016/j.ic.2011.04.003> "H. L. Bodlaender, A. M. C. A. Koster. Treewidth Computations II. Lower Bounds. Information and Computation 209(7) 2011"
[3]: <https://doi.org/10.4230/LIPIcs.ICDT.2019.12> "S. Maniu, P. Senellart, S. Jog. An Experimental Study of the Treewidth of Real-World Graph Data. ICDT 2019"
[4]: <https://silviu.maniu.info/>
[5]: <https://scholar.google.com/citations?user=N0Lv5FUAAAAJ&hl=en>
[6]: <https://zenodo.org/records/15068283>
[7]: <https://doi.org/10.7155/jgaa.v30i1.3100> "C. Komusiewicz, N. Morawietz, F. Sommer, L. P. Staus. The Parameter Report: An Orientation Guide for Data-Driven Parameterization. JGAA 30(1) 2026"
[8]: <https://doi.org/10.1007/s10107-024-02137-5> "R. Y. Zhang. Complexity of chordal conversion for sparse semidefinite programs with small treewidth. Mathematical Programming 213, 2025"
[9]: <https://www.microsoft.com/en-us/research/wp-content/uploads/2011/02/MSR-TR-2011-22.pdf> "R. Mateescu. Treewidth in Industrial SAT Benchmarks. Microsoft Research, MSR-TR-2011-22, 2011"
[10]: <https://snap.stanford.edu/data/>
[11]: <https://bird-bench.github.io/>
[12]: <https://github.com/lerocha/chinook-database>
[13]: <https://github.com/jpwhite3/northwind-SQLite3>
[14]: <https://github.com/bradleygrant/sakila-sqlite3>
[15]: <https://github.com/lsils/benchmarks>
[16]: <https://github.com/cad-polito-it/I99T>
[17]: <https://github.com/verilog-to-routing/vtr-verilog-to-routing>
[18]: <https://www.cs.ubc.ca/~hoos/SATLIB/benchm.html>
[19]: <https://github.com/MATPOWER/matpower>
[20]: <https://chrsmrrs.github.io/datasets/>
[21]: <https://geneontology.org/>
[22]: <https://hpo.jax.org/>
[23]: <https://disease-ontology.org/>
[24]: <https://doi.org/10.1109/JSAC.2011.111002> "S. Knight, H. X. Nguyen, N. Falkner, R. Bowden, M. Roughan. The Internet Topology Zoo. IEEE Journal on Selected Areas in Communications 29(9) 2011"
[25]: <https://konect.unamur.be/networks/opsahl-powergrid/>
[26]: <https://doi.org/10.1007/978-1-4612-0515-9> "R. G. Downey, M. R. Fellows. Parameterized Complexity. Springer 1999, Section 1.8"
[27]: <https://benchmark-database.de/>
[28]: <https://doi.org/10.1080/15427951.2016.1182952> "A. B. Adcock, B. D. Sullivan, M. W. Mahoney. Tree Decompositions and Social Graphs. Internet Mathematics 12(5) 2016"
[29]: <https://doi.org/10.1145/3769788> "M. Liao, Y. Pan, R.-H. Li, G. Wang. Efficient Exact Resistance Distance Computation on Small-Treewidth Graphs: A Labelling Approach. Proceedings of the ACM on Management of Data 3(6) 2025"
[30]: <https://web.archive.org/web/20231208231849/http://www.diag.uniroma1.it/challenge9/>
[31]: <https://zenodo.org/records/11561225> "SAT Competition 2009 Application Track Benchmarks"
[32]: <https://github.com/Tractables/goatd> "G. Van den Broeck. goatd, version 0.3.1"
[33]: <https://pacechallenge.org/2017/treewidth/> "PACE 2017, Track A: Treewidth. Appendices A and B"
[34]: <https://github.com/holgerdell/td-validate/>
[35]: <https://github.com/smaniu/treewidth/tree/4f604d8e88d8a4e2d7d73a53e4ca69ea22ae1d7c> "Treewidth v1.0.0, 30 December 2020 snapshot"
