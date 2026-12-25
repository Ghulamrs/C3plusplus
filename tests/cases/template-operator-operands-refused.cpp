// `m(i, i) = s` through a const table: its operator() gives a `const T &`, which nothing assigns to - refused at the instantiation.
struct Ratio {
    int n, d;
};

template <class T, int N>
class Table {
    T at_[N][N];

public:
    T &operator()(int i, int j) { return at_[i][j]; }
    const T &operator()(int i, int j) const { return at_[i][j]; }
};

template <class T, int N>
void fill(const Table<T, N> &m, const T &s) {
    for (int i = 0; i < N; ++i)
        m(i, i) = s;
}

int main() {
    Table<Ratio, 2> t;
    Ratio r;
    r.n = 1;
    r.d = 2;
    fill(t, r);
    return 0;
}
