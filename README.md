[![Linux](https://github.com/smaniu/treewidth/actions/workflows/ci-linux.yml/badge.svg)](https://github.com/smaniu/treewidth/actions/workflows/ci-linux.yml)
[![macOS](https://github.com/smaniu/treewidth/actions/workflows/ci-macos.yml/badge.svg)](https://github.com/smaniu/treewidth/actions/workflows/ci-macos.yml)
[![MIT licensed](https://img.shields.io/badge/license-MIT-blue.svg)](https://raw.githubusercontent.com/smaniu/treewidth/master/LICENSE)

This repository contains the source code for evaluation of lower and upper bounds of the
treewidth of undirected graphs. It implements a subset of the algorithms
described in [this paper][1] and [this paper][2]. 

Experimental results were published in our ICDT 2019 paper [An Experimental Study of the Treewidth of Real-World Graph Data][3].

# Compiling

The project builds with CMake (3.20+):

    cmake -B build
    cmake --build build

The output binary is *build/treedecomp*. Two more programs are built, for graphs
too large for it (see [Profile of very large graphs](#profile-of-very-large-graphs)).

## Dependencies

The code needs the Boost C++ library headers (1.81 or later), and specifically
the flat hash map (no Boost library is linked). CMake locates them via
`find_package(Boost)`; on Debian/Ubuntu install them with `apt-get install
libboost-dev`; on macOS with `brew install boost`.

# Testing

The test suite (using Catch2, in `tests/`) covers graph operations, the
upper/lower bound heuristics, and decomposition verification. 

It is built by default alongside `treedecomp` and run via CTest:

    cmake -B build
    cmake --build build
    ctest --test-dir build --output-on-failure

# Usage

The program expects as input a graph in the following format, one edge per line:
    
    node1 <TAB> node2

where *node1* and *node2* are the endpoints of the edge, as non-negative
integers. Spaces can be used in place of the tab, and edges between a node and
itself are ignored. A line having anything else, such as a comment or an edge
weight, is an error.

The usage is the following:

    ./treedecomp --upper <graph_file> [<method> [<partial_degree>]]
    ./treedecomp --lower <graph_file> [<lb> [<meta>]]
    ./treedecomp --profile <graph_file> [<method>]

where *graph_file* is the name of the graph file, and:

* `--upper` computes an upper bound on the treewidth and a tree decomposition
* `--lower` computes a lower bound on the treewidth
* `--profile` computes, in a single run, what is left by the partial
  decomposition of every width (see [Profile](#profile))

The parameters of `--upper` and `--profile` are:

* *method* is the criterion by which each node is chosen next in the
  elimination ordering, and can have the following values: **0** minimum
  degree (default), **1** minimum fill in, **2** minimum degree+fill in, and
  **3** the reverse of a maximum cardinality search
* *partial_degree* is the maximum degree at which the decomposition will stop
  (only for `--upper`, **0** for a full decomposition, the default); in this
  case, the output files will contain a partial decomposition -- this is useful
  for large graphs. The decomposition stops at the first chosen node having a
  larger degree; with a method other than **0**, nodes of smaller degree can
  remain in the graph

The parameters of `--lower` are:

* *lb* is the lower bound estimator: **0** MMD (default), **1** MMD+, and **2**
  Delta2D
* *meta* is the heuristic applied on top of it: **0** none (default), **1** LBN,
  and **2** LBN+

The exit status is 0 if the output files have been written, and 1 otherwise.
 
## Output

The output of `--upper` is a file named
`<graph_file>.<method>.<partial_degree>.dec` containing the tree decomposition.

The format is the following:
    
    <treewidth>
    <number_nodes>
    <node_list>

*treewidth* is a number representing the estimated treewidth, *number_nodes* is
the number of nodes in the tree decomposition of the graph.

*node_list* contains *number_nodes* blocks representing the tree nodes, each in
the following format:
    
    <node_id>
    <num_nodes>
    <node_list>
    <parent_id>
    <num_children>
    [<child_list>]

*node_id* is the id of the nodes, *num_nodes* is the number of graph nodes in
the tree node, *node_list* is a whitespace delimited list of the nodes,
*parent_id* is the id of the parent of the node in the tree, *num_children* is
the number of child nodes in the tree, and *child_list* is the list of their ids
(if any).

The file having the extension `.stat` instead of `.dec` contains one line with
the upper bound and the times taken by the decomposition and by building the
tree, in seconds. It is followed by one line for each width reached, with the
width, the number of nodes and of edges (fill included) of the graph left at
that width, and their ratios to those of the original graph. In the last line,
the graph left is the last bag.

The output of `--lower` is a file named `<graph_file>.<meta>.<lb>..lb`,
containing the lower bound and the time taken, in seconds.

## Profile

The output of `--profile` is a file named `<graph_file>.<method>.profile`, having
a header line and then one tab-separated line for each width at which the core
(the graph left by the partial decomposition of that width) changes. For a width
between two lines, the line of the smaller one applies. The columns are:

* *width* is the maximum degree of the eliminated nodes, that is, the
  *partial_degree* of `--upper`. In the first line it is 0, and the core is the
  whole graph (whereas a *partial_degree* of 0 means a full decomposition)
* *core_edges* and *core_edges_ratio* are the number of edges in the core, and
  its ratio to the edges of the original graph. The fill edges added by the
  decomposition are counted, so the ratio can be greater than 1
* *core_nodes* and *core_nodes_ratio* are the same for the nodes
* *fringe_height* is the height, in nodes, of the elimination forest of the
  eliminated nodes (the fringe), an upper bound on their tree-depth
* *fringe_components* and *largest_component* are the number of connected
  components of the fringe, and the number of nodes of the largest one

In the last line the width is the upper bound on the treewidth, the core is empty,
and the fringe is the entire graph. The nodes which fit in the last bag are not
eliminated one by one: the height counts all of them, so in this line it can be
larger than the height of the elimination forest.

The core gets denser as nodes are eliminated, so on many graphs its number of
edges decreases and then increases again, sometimes above that of the original
graph. The width having the core with the fewest edges is printed at the end of
the run. If it is close to the upper bound, that core can be a small clique, which
is only the end of a full decomposition.

## Profile of very large graphs

`treedecomp` stores the entire decomposition tree with `--upper`, and all the fill
edges of the core with `--profile`. Both can run out of memory if the core has
billions of edges. This program computes the same profile without storing either,
only for the minimum degree elimination ordering:

    ./profile_implicit <graph_file> [<stored_width> [<order_file>]]

The output is a file named `<graph_file>.implicit.profile`, having the columns
*width*, *core_edges*, *core_edges_ratio*, *core_nodes* and *core_nodes_ratio*
described above. The parameters are:

* *stored_width* is the width up to which the fill edges are still stored, which
  is faster while they are few (default **20**). A larger value can help on graphs
  having nodes of very large degree, but needs more memory
* *order_file* is an optional output file, having one line for each eliminated
  node: the node, its degree, and the number of edges of the core at that time

Nodes of the same degree are not eliminated in the same order as in `treedecomp`,
so that the results can differ slightly beyond width 2.

The elimination ordering can be checked by a second program, which computes the
degrees with another algorithm, from the graph and the ordering alone. Its exit
status is 1 if a degree is different, or if the ordering is incomplete:

    ./check_order [--prefix] <graph_file> <order_file>

With `--prefix`, the ordering can be incomplete, and only its nodes are checked.

The two largest graphs of the [results](#results) were measured in this way, on
one thread: DBpedia (31 million edges, a *stored_width* of 100) in 1 h 40 min and
8 GB of memory, and LiveJournal (35 million edges) in 3 h 51 min and 2 GB.

# Results

We have bounds on the treewidth of 11,901 graphs, measured with this code or taken
from other studies ([Parameter Report][7], [Zhang][8], [Mateescu][9], [Adcock et
al.][28], [Liao et al.][29]). They include the 25 graphs of the [ICDT 2019
paper][3], 23 of them with better bounds than in the paper.

## Bounds by domain

![Lower and upper bounds on the treewidth against the number of vertices, for 12 domains](figures/bounds.svg)

Each vertical bar is a graph having at least 1,000 vertices, from its lower to its
upper bound.

The dashed line, also in the last figure below, is at width 66. A dynamic program
over a tree decomposition of width $k$ often takes a time that grows like $2^k$,
and 66 is the largest $k$ for which $2^k$ is at most $10^{20}$. This is the
*klam value* of $2^k$, defined by [Downey and Fellows][26], who propose the limit
of $10^{20}$ steps.

## Partial decompositions

![Size of the core against the width of the partial decomposition, for 12 domains](figures/cores.svg)

The *core* is what a partial decomposition leaves (see [Profile](#profile)). Its
size is its number of edges, fill included, relative to the original graph. Each
grey line is a graph, and the blue line is their median. The vertical scale is
logarithmic above 1, where the core is larger than the graph. The core shrinks to a
small part of the graph for power grids and version histories, but not for
circuits or social networks.

The largest and densest graphs of the 2019 study, decomposed entirely:

![Size of the core at all widths, for the ten hardest graphs](figures/hardest.svg)

The dot is the largest core. For LiveJournal, it has 8,828 times the edges of the
graph.

## The graphs of the 2019 study

![Bounds on the treewidth of the graphs of the ICDT 2019 paper that this code improved, in 2019 and now, by type of graph](figures/bounds2019.svg)

The figure shows only the graphs of the [ICDT 2019 paper][3] for which this code
now gives a better bound, by the types of the paper. A dot marks an improved bound.

Bounds improved by others are not in the figure: the exact treewidth of the US power
grid, 17, was computed by the [Parameter Report][7].

## Improved bounds of other papers

![Published bounds and the better bounds of this code, for five other papers](figures/others.svg)

The figure shows only the bounds that this code improved. A graph can be in more than
one panel. Together with the previous figure, these are 353 graphs.

- [Mateescu, MSR-TR 2011][9] (SAT formulas) and [Zhang, Math. Program. 2024][8] (power
  grids): each dot is a bound, and the diagonal is where both bounds are equal. The two
  panels have different scales.
- [Liao et al., PACMMOD 2025][29], [Adcock et al., Internet Math. 2016][28] and
  [Komusiewicz et al., JGAA 2026][7] (the Parameter Report): only upper bounds were
  improved. The numbers are the published bound and ours.

Mateescu computed the lower bounds on formulas simplified while they are read, and we
use the whole formula. Part of the gain on the lower bounds comes from this.

<!-- TODO: link to the Zenodo record of the results, once it exists -->

# Datasets

The graphs of the ICDT 2019 paper are available [here][6], except CitHeph, Enron,
Gnutella and Pa, which come from [SNAP][10] (cit-HepPh, email-Enron,
p2p-Gnutella31 and roadNet-PA), and PowerGrid, which comes from [KONECT][25] (opsahl-powergrid).

<!-- TODO: link to the graphs that we converted, once they are on Zenodo -->

The other graphs come from the following sources:

| Domain | Source |
|---|---|
| Relational databases | 20 databases of [BIRD][11]; the samples [Chinook][12], [Northwind][13] and [Sakila][14] |
| Version histories | the commits of 20 projects, such as [Linux](https://github.com/torvalds/linux), [Rust](https://github.com/rust-lang/rust) and [Git](https://github.com/git/git) |
| Circuits | [EPFL][15], [ITC'99][16], and ISCAS'85 as distributed with [VTR][17] |
| SAT formulas | [SATLIB][18]; the formulas of [Mateescu][9], from the [Global Benchmark Database][27], and four of them from the [archive of the SAT 2009 competition][31] |
| Control-flow graphs | [SQLite](https://www.sqlite.org/) 3.50.4 and [Lua](https://www.lua.org/) 5.4.7, compiled with gcc |
| Power grids | [MATPOWER][19]; bounds of [Zhang][8] |
| Molecules, proteins | NCI1 and PROTEINS of [TUDataset][20] |
| Ontologies | [Gene Ontology][21], [Human Phenotype Ontology][22], [Disease Ontology][23] |
| Provider networks | [Internet Topology Zoo][24] |
| Package dependencies | Ubuntu 24.04 |
| Road networks | California, Pennsylvania and Texas from [SNAP][10]; the networks of [Liao et al.][29], from the [9th DIMACS challenge][30] |
| Social, web, co-authorship and other networks | [SNAP][10], and the collection of the [Parameter Report][7] |

# Contributors

* [Silviu Maniu][4] -- upper, lower bound algorithm
* [Suraj Sanjay Jog][5] -- meta-algorithms for lower bounds

# AI disclosure

The optimization pass on the code and the orchestration of the experiments were
made by Claude, by Anthropic. The results and the final outputs were checked by a
human.

# License

The source code is provided as-is under an MIT License.
  
[1]: <https://doi.org/10.1016/j.ic.2009.03.008> "H. L. Bodlaender, A. M. C. A. Koster. Treewidth Computations I. Upper Bounds. Information and Computation 208(3) 2010"
[2]: <https://doi.org/10.1016/j.ic.2011.04.003> "H. L. Bodlaender, A. M. C. A. Koster. Treewidth Computations II. Lower Bounds. Information and Computation 209(7) 2011"
[3]: <https://arxiv.org/pdf/1901.06862> "S. Maniu, P. Senellart, S. Jog. An Experimental Study of the Treewidth of Real-World Graph Data. ICDT 2019"
[4]: <https://silviu.maniu.info/>
[5]: <https://scholar.google.com/citations?user=N0Lv5FUAAAAJ&hl=en>
[6]: <https://zenodo.org/records/15068283>
[7]: <https://doi.org/10.7155/jgaa.v30i1.3100> "C. Komusiewicz, N. Morawietz, F. Sommer, L. P. Staus. The Parameter Report: An Orientation Guide for Data-Driven Parameterization. JGAA 30(1) 2026"
[8]: <https://doi.org/10.1007/s10107-024-02137-5> "R. Y. Zhang. Complexity of chordal conversion for sparse semidefinite programs with small treewidth. Mathematical Programming 2024"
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
[31]: https://zenodo.org/records/11561225
