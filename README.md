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

The output binary is *build/treedecomp*.

## Dependencies

The code needs the Boost C++ library headers, and specifically the Fibonacci
heap implementation (no Boost library is linked). CMake locates them via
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

* *method* is the criteria by which each node is chosen next in the
  decomposition sequence, and can have the following values: **0** minimum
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

# Datasets

This code has been tested with the graph datasets available [here][6]

# Contributors

* [Silviu Maniu][4] -- upper, lower bound algorithm
* [Suraj Sanjay Jog][5] -- meta-algorithms for lower bounds

# License

The source code is provided as-is under an MIT License.
  
[1]: <http://www.math2.rwth-aachen.de/~koster/paper/boko09a.pdf> "H. L. Bodlaender, A. M. C. A. Koster. Treewidth Computations I. Upper Bounds. Information and Computation 208(3) 2010"
[2]: <http://www.cs.uu.nl/research/techreps/repo/CS-2010/2010-022.pdf> "H. L. Bodlaender, A. M. C. A. Koster. Treewidth Computations II. Lower Bounds. Information and Computation 209(7) 2011"
[3]: <https://arxiv.org/pdf/1901.06862> "S. Maniu, P. Senellart, S. Jog. An Experimental Study of the Treewidth of Real-World Graph Data. ICDT 2019"
[4]: <https://silviu.maniu.info/>
[5]: <https://scholar.google.com/citations?user=N0Lv5FUAAAAJ&hl=en>
[6]: <https://zenodo.org/records/15068283>
