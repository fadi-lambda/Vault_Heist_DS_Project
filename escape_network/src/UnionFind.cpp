#include "UnionFind.h"

namespace EscapeNetwork {

UnionFind::UnionFind(int n) {
    if (n <= 0) {
        return;
    }
    parent.resize(n);
    rank.assign(n, 0);
    for (int i = 0; i < n; ++i) {
        parent[i] = i;
    }
    componentCount = n;
}

bool UnionFind::isValid(int x) const {
    return x >= 0 && x < static_cast<int>(parent.size());
}

int UnionFind::find(int x) {
    if (!isValid(x)) {
        return -1;
    }
    int root = x;
    while (parent[root] != root) {
        root = parent[root];
    }
    // Path compression: point every node along the path directly to root.
    while (parent[x] != root) {
        const int next = parent[x];
        parent[x] = root;
        x = next;
    }
    return root;
}

bool UnionFind::unite(int x, int y) {
    const int rx = find(x);
    const int ry = find(y);
    if (rx < 0 || ry < 0 || rx == ry) {
        return false;
    }
    if (rank[rx] < rank[ry]) {
        parent[rx] = ry;
    } else if (rank[rx] > rank[ry]) {
        parent[ry] = rx;
    } else {
        parent[ry] = rx;
        ++rank[rx];
    }
    --componentCount;
    return true;
}

bool UnionFind::connected(int x, int y) {
    const int rx = find(x);
    const int ry = find(y);
    return rx >= 0 && rx == ry;
}

int UnionFind::getComponentCount() const {
    return componentCount;
}

int UnionFind::size() const {
    return static_cast<int>(parent.size());
}

} // namespace EscapeNetwork
