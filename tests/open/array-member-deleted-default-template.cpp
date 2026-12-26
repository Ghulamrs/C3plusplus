// twin: an array member of a class whose default constructor is deleted
class Cell {
    int v_;

public:
    Cell() = delete;
    Cell(int v);
};
Cell::Cell(int v) : v_(v) {}
template <class T, int N> class Row {
    T items_[N];
    int n_;

public:
    Row() : n_(N) {}
    int size() const { return n_; }
};
int main() { Row<Cell, 3> r; return r.size() - 3; }
