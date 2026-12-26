// A class template's constructor over an array member of a class: the elements built in order by their default constructor,
// and those built destroyed, last first, when a later element or a later member throws (the ledger).
#include "lifetime.h"
#include <cstdio>

class Cell {
    int id_;

public:
    Cell();
    ~Cell();
    int id() const;
};
static int cellsMade = 0, cellLimit = 1000;
Cell::Cell() : id_(cellsMade) {
    if (cellsMade == cellLimit) throw cellsMade;
    ++cellsMade;
    lfBuilt(this, "Cell");
}
Cell::~Cell() {
    lfGone(this, "Cell");
    std::printf("  cell %d gone\n", id_);
}
int Cell::id() const { return id_; }

class Fuse {
public:
    Fuse();
    ~Fuse();
};
static bool fuseBlows = false;
Fuse::Fuse() {
    if (fuseBlows) throw -1;
    lfBuilt(this, "Fuse");
}
Fuse::~Fuse() { lfGone(this, "Fuse"); }

struct Money {
    int units, cents;
    Money();
};
Money::Money() : units(7), cents(50) {}

template <class T, int R, int C>
class Matrix {
    T at_[R][C];
    int rows_;

public:
    Matrix() : rows_(R) {}
    T &operator()(int i, int j) { return at_[i][j]; }
    int rows() const { return rows_; }
};

template <class T, int N>
class Fused {
    T items_[N];
    Fuse fuse_;
    int n_;

public:
    Fused() : n_(N) {}
    T &at(int i) { return items_[i]; }
    int size() const { return n_; }
};

int main() {
    lfWatch();
    {
        Matrix<Cell, 2, 3> m;
        std::printf("matrix of %d rows: %d %d %d / %d %d %d\n", m.rows(), m(0, 0).id(), m(0, 1).id(), m(0, 2).id(), m(1, 0).id(), m(1, 1).id(), m(1, 2).id());
        Matrix<Money, 2, 2> p;
        std::printf("money %d.%d and %d.%d\n", p(0, 0).units, p(0, 0).cents, p(1, 1).units, p(1, 1).cents);
        Fused<Cell, 3> f;
        std::printf("fused %d: %d %d %d\n", f.size(), f.at(0).id(), f.at(1).id(), f.at(2).id());
    }
    cellLimit = cellsMade + 4;
    try {     // the fifth element throws: the four built are destroyed, last first
        Matrix<Cell, 2, 3> m;
        std::printf("not reached %d\n", m.rows());
    } catch (int e) {
        std::printf("element %d threw\n", e);
    }
    cellLimit = 1000;
    fuseBlows = true;
    try {     // the member after the array throws: its three elements are destroyed
        Fused<Cell, 3> f;
        std::printf("not reached %d\n", f.size());
    } catch (int e) {
        std::printf("the fuse threw %d\n", e);
    }
    fuseBlows = false;
    {
        Matrix<Cell, 5, 4> big;     // twenty elements: a loop's count, not one guard each
        std::printf("big of %d rows: %d to %d\n", big.rows(), big(0, 0).id(), big(4, 3).id());
    }
    cellLimit = cellsMade + 18;
    try {     // the nineteenth of twenty throws
        Matrix<Cell, 5, 4> big;
        std::printf("not reached %d\n", big.rows());
    } catch (int e) {
        std::printf("element %d of the big one threw\n", e);
    }
    return 0;
}
