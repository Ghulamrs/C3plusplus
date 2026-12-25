// An operator returning a class by value, its result assigned under a template's binding: a member's, a free function's,
// over elements, in a class template, and of a class with a destructor (the ledger).
#include "lifetime.h"
#include <cstdio>

struct Vec {
    int x, y;
    Vec();
    Vec(int a, int b);
    Vec operator+(const Vec &o) const;
};
Vec::Vec() : x(0), y(0) {}
Vec::Vec(int a, int b) : x(a), y(b) {}
Vec Vec::operator+(const Vec &o) const { return Vec(x + o.x, y + o.y); }
Vec operator-(const Vec &a, const Vec &b) { return Vec(a.x - b.x, a.y - b.y); }
Vec operator*(const Vec &a, const Vec &b) { return Vec(a.x * b.x, a.y * b.y); }

class Counted {
    int v_;

public:
    Counted();
    Counted(int v);
    Counted(const Counted &o);
    ~Counted();
    Counted &operator=(const Counted &o);
    Counted operator+(const Counted &o) const;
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
int Counted::value() const { return v_; }

template <class T>
T add(const T &a, const T &b) {
    T c;
    c = a + b;
    return c;
}

template <class T>
T span(const T &lo, const T &hi) {
    T d;
    d = hi - lo;
    return d;
}

template <class T>
void accumulate(T &into, const T *v, int n) {
    for (int i = 0; i < n; ++i)
        into = into + v[i];
}

template <class T>
T total(const T *v, int n) {
    T s = T();
    for (int i = 0; i < n; ++i)
        s = s + v[i];
    return s;
}

template <class T>
T scaled(const T &a, const T &k, const T &off) {
    T r;
    r = a * k + off;
    return r;
}

template <class T, int N>
class Path {
    T at_[N];
    int n_;

public:
    Path() : n_(0) {}
    void push(const T &p) { at_[n_++] = p; }
    T end() const {
        T e = T();
        for (int i = 0; i < n_; ++i)
            e = e + at_[i];
        return e;
    }
    void shift(const T &by) {
        for (int i = 0; i < n_; ++i)
            at_[i] = at_[i] + by;
    }
    Path &operator+=(const Path &o) {
        for (int i = 0; i < o.n_; ++i)
            push(o.at_[i]);
        return *this;
    }
};

int main() {
    lfWatch();
    Vec a(1, 2), b(10, 20);
    Vec c = add(a, b);
    Vec d = span(a, b);
    std::printf("add %d,%d span %d,%d ints %d %d\n", c.x, c.y, d.x, d.y, add(3, 4), span(3, 10));
    Vec steps[3] = {Vec(1, 0), Vec(0, 2), Vec(3, 3)};
    Vec at(100, 100);
    accumulate(at, steps, 3);
    Vec sum = total(steps, 3);
    Vec sc = scaled(a, b, c);
    std::printf("at %d,%d total %d,%d scaled %d,%d\n", at.x, at.y, sum.x, sum.y, sc.x, sc.y);
    int ns[4] = {1, 2, 3, 4};
    int n0 = 10;
    accumulate(n0, ns, 4);
    std::printf("ints %d %d %d\n", n0, total(ns, 4), scaled(2, 3, 4));

    Path<Vec, 8> p, q;
    p.push(a);
    p.push(b);
    q.push(c);
    p += q;
    p.shift(Vec(1, 1));
    Vec e = p.end();
    std::printf("path end %d,%d\n", e.x, e.y);
    Path<int, 4> pi;
    pi.push(5);
    pi.push(6);
    pi.shift(10);
    std::printf("path of ints %d\n", pi.end());

    {
        Counted ten(10), twenty(20), acc(100);
        Counted run[2];
        run[0] = ten;
        run[1] = twenty;
        accumulate(acc, run, 2);
        std::printf("counted %d\n", acc.value());
    }
    return 0;
}
