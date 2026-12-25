// A square table over a number type: an operator's operand another operator's result or the element a call's reference gives,
// `*this = *this + o`, and `r(i, j) = s` - over int, a ratio, and a class with a destructor (the ledger).
#define LF_BALANCE_ONLY     // a result returned by value: how many are built is the implementation's choice
#include "lifetime.h"
#include <cstdio>

struct Ratio {
    int n, d;
    Ratio();
    Ratio(int a, int b);
    Ratio operator+(const Ratio &o) const;
    Ratio operator*(const Ratio &o) const;
};
Ratio::Ratio() : n(0), d(1) {}
Ratio::Ratio(int a, int b) : n(a), d(b) {}
Ratio Ratio::operator+(const Ratio &o) const { return Ratio(n * o.d + o.n * d, d * o.d); }
Ratio Ratio::operator*(const Ratio &o) const { return Ratio(n * o.n, d * o.d); }

class Counted {
    int v_;

public:
    Counted();
    Counted(int v);
    Counted(const Counted &o);
    ~Counted();
    Counted &operator=(const Counted &o);
    Counted operator+(const Counted &o) const;
    Counted operator*(const Counted &o) const;
    int value() const;
};
Counted::Counted() : v_(0) { lfBuilt(this, "Counted"); }
Counted::Counted(int v) : v_(v) { lfBuilt(this, "Counted"); }
Counted::Counted(const Counted &o) : v_(o.v_) { lfBuilt(this, "Counted"); }
Counted::~Counted() { lfGone(this, "Counted"); }
Counted &Counted::operator=(const Counted &o) {
    v_ = o.v_;
    return *this;
}
Counted Counted::operator+(const Counted &o) const { return Counted(v_ + o.v_); }
Counted Counted::operator*(const Counted &o) const { return Counted(v_ * o.v_); }
int Counted::value() const { return v_; }

template <class T, int N>
class Table {
    T at_[N][N];

public:
    T &operator()(int i, int j) { return at_[i][j]; }
    const T &operator()(int i, int j) const { return at_[i][j]; }
    Table operator+(const Table &o) const {
        Table r;
        for (int i = 0; i < N; ++i)
            for (int j = 0; j < N; ++j)
                r.at_[i][j] = at_[i][j] + o.at_[i][j];
        return r;
    }
    Table &operator+=(const Table &o) {
        *this = *this + o;
        return *this;
    }
};

template <class T, int N>
Table<T, N> product(const Table<T, N> &a, const Table<T, N> &b) {
    Table<T, N> r;
    for (int i = 0; i < N; ++i)
        for (int j = 0; j < N; ++j) {
            T s = T();
            for (int k = 0; k < N; ++k)
                s = s + a(i, k) * b(k, j);
            r(i, j) = s;
        }
    return r;
}

template <class T, int N>
T trace(const Table<T, N> &m) {
    T s = T();
    for (int i = 0; i < N; ++i)
        s = s + m(i, i);
    return s;
}

template <class T, int N>
T weighed(const Table<T, N> &m, const T &w, const T &base) {
    T s = T();
    for (int i = 0; i < N; ++i)
        s = s + m(i, i) * w + base * m(0, i);
    return s;
}

int main() {
    lfWatch();
    Table<int, 2> a, b;
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j) {
            a(i, j) = i * 2 + j + 1;
            b(i, j) = i == j ? 2 : 1;
        }
    Table<int, 2> ab = product(a, b);
    ab += a;
    std::printf("ints %d %d %d %d trace %d weighed %d\n", ab(0, 0), ab(0, 1), ab(1, 0), ab(1, 1), trace(ab), weighed(ab, 3, 2));

    Table<Ratio, 2> h, k;
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j) {
            h(i, j) = Ratio(1, i + j + 1);
            k(i, j) = Ratio(i + 1, j + 2);
        }
    Table<Ratio, 2> hk = product(h, k);
    hk += h;
    Ratio t = trace(hk);
    Ratio w = weighed(hk, Ratio(1, 2), Ratio(2, 1));
    std::printf("ratios %d/%d %d/%d %d/%d %d/%d trace %d/%d weighed %d/%d\n", hk(0, 0).n, hk(0, 0).d, hk(0, 1).n, hk(0, 1).d,
                hk(1, 0).n, hk(1, 0).d, hk(1, 1).n, hk(1, 1).d, t.n, t.d, w.n, w.d);

    {
        Table<Counted, 2> c, d;
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 2; ++j) {
                c(i, j) = Counted(i + j + 1);
                d(i, j) = Counted(i * j + 2);
            }
        Table<Counted, 2> cd = product(c, d);
        cd += c;
        Counted tr = trace(cd);
        Counted we = weighed(cd, Counted(3), Counted(2));
        std::printf("counted %d %d %d %d trace %d weighed %d\n", cd(0, 0).value(), cd(0, 1).value(), cd(1, 0).value(),
                    cd(1, 1).value(), tr.value(), we.value());
    }
    return 0;
}
