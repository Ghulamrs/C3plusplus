// An operator's result of a class with a destructor, in a template: `c = a + b`, `c = (a + b) * w`, `s = s + a(i, k) * b(k, j)`,
// `r(i, j) = s`, `*this = *this + o`. The temporary dies at its full expression's end, and is unwound when a later operator
// throws while it lives (the ledger).
#define LF_BALANCE_ONLY     // a result returned by value: how many are built is the implementation's choice
#include "lifetime.h"
#include <cstdio>

class Amount {
    int v_;

public:
    Amount();
    Amount(int v);
    Amount(const Amount &o);
    ~Amount();
    Amount &operator=(const Amount &o);
    Amount operator+(const Amount &o) const;
    Amount operator*(const Amount &o) const;
    int value() const;
};
Amount::Amount() : v_(0) { lfBuilt(this, "Amount"); }
Amount::Amount(int v) : v_(v) { lfBuilt(this, "Amount"); }
Amount::Amount(const Amount &o) : v_(o.v_) { lfBuilt(this, "Amount"); }
Amount::~Amount() { lfGone(this, "Amount"); }
Amount &Amount::operator=(const Amount &o) {
    v_ = o.v_;
    return *this;
}
Amount Amount::operator+(const Amount &o) const {
    if (v_ + o.v_ > 1000) throw v_ + o.v_;
    return Amount(v_ + o.v_);
}
Amount Amount::operator*(const Amount &o) const {
    if (v_ * o.v_ > 1000) throw -(v_ * o.v_);
    return Amount(v_ * o.v_);
}
int Amount::value() const { return v_; }

template <class T, int N>
class Grid {
    T at_[N][N];

public:
    T &operator()(int i, int j) { return at_[i][j]; }
    const T &operator()(int i, int j) const { return at_[i][j]; }
    Grid operator+(const Grid &o) const {
        Grid r;
        for (int i = 0; i < N; ++i)
            for (int j = 0; j < N; ++j)
                r.at_[i][j] = at_[i][j] + o.at_[i][j];
        return r;
    }
    Grid &operator+=(const Grid &o) {
        *this = *this + o;
        return *this;
    }
};

template <class T, int N>
Grid<T, N> product(const Grid<T, N> &a, const Grid<T, N> &b) {
    Grid<T, N> r;
    for (int i = 0; i < N; ++i)
        for (int j = 0; j < N; ++j) {
            T s = T();
            for (int k = 0; k < N; ++k)
                s = s + a(i, k) * b(k, j);
            r(i, j) = s;
        }
    return r;
}

template <class T>
T blend(const T &a, const T &b, const T &w) {
    T c;
    c = a + b;
    c = (a + b) * w;
    return c;
}

template <class T>
void fill(Grid<T, 2> &g, int base, int step) {
    for (int i = 0; i < 2; ++i)
        for (int j = 0; j < 2; ++j)
            g(i, j) = T(base + step * (i * 2 + j));
}

int main() {
    lfWatch();
    {
        Grid<Amount, 2> c, d;
        fill(c, 1, 1);
        fill(d, 2, 3);
        Grid<Amount, 2> cd = product(c, d);
        cd += c;
        Amount m = blend(Amount(2), Amount(3), Amount(4));
        std::printf("amounts %d %d %d %d blend %d\n", cd(0, 0).value(), cd(0, 1).value(), cd(1, 0).value(), cd(1, 1).value(), m.value());
    }
    try {     // the sum throws while the product's temporary lives
        Grid<Amount, 2> c, d;
        fill(c, 20, 2);
        fill(d, 30, 1);
        Grid<Amount, 2> cd = product(c, d);
        std::printf("not reached %d\n", cd(0, 0).value());
    } catch (int e) {
        std::printf("sum past the limit: %d\n", e);
    }
    try {     // the product throws, alone
        Grid<Amount, 2> c, d;
        fill(c, 40, 1);
        fill(d, 50, 1);
        Grid<Amount, 2> cd = product(c, d);
        std::printf("not reached %d\n", cd(0, 0).value());
    } catch (int e) {
        std::printf("product past the limit: %d\n", e);
    }
    try {     // the product throws while the sum's temporary lives
        Amount m = blend(Amount(20), Amount(30), Amount(100));
        std::printf("not reached %d\n", m.value());
    } catch (int e) {
        std::printf("blend past the limit: %d\n", e);
    }
    try {     // an element's sum throws part of the way through `*this + o`
        Grid<Amount, 2> c, d;
        fill(c, 300, 100);
        fill(d, 300, 100);
        c += d;
        std::printf("not reached %d\n", c(0, 0).value());
    } catch (int e) {
        std::printf("grid past the limit: %d\n", e);
    }
    return 0;
}
