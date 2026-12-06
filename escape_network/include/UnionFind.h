#pragma once

#include "Containers.h"

namespace EscapeNetwork {

// Disjoint Set Union (Union-Find) with path compression and union by rank.
class UnionFind {
public:
    explicit UnionFind(int n);

    // Returns the representative root of x, or -1 if x is out of range.
    int find(int x);

    // Merges the sets containing x and y. Returns true if they were disjoint
    // and merged, false if already connected or either index is out of range.
    bool unite(int x, int y);

    // Returns true if x and y are valid and belong to the same set.
    bool connected(int x, int y);

    int getComponentCount() const;
    int size() const;

private:
    bool isValid(int x) const;

    DynArray<int> parent;
    DynArray<int> rank;
    int componentCount = 0;
};

} // namespace EscapeNetwork
