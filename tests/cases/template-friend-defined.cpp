// Friend functions defined in a class template: operator+, operator==, operator!=, operator<, swap and two named ones.
// (The same program in a namespace, its friends found by ADL from outside, is tests/open/template-friend-defined-namespace-adl.)
#include <cstdio>

struct Cents {
    int v;
    Cents() : v(0) {}
    explicit Cents(int n) : v(n) {}
    friend Cents operator+(const Cents &a, const Cents &b) { return Cents(a.v + b.v); }
    friend bool operator==(const Cents &a, const Cents &b) { return a.v == b.v; }
};

template <class T, int N>
class Vec {
    T at_[N];
    int used_;

public:
    Vec() : used_(0) {}
    void push(const T &v) { if (used_ < N) at_[used_++] = v; }
    int size() const { return used_; }
    const T &operator[](int i) const { return at_[i]; }

    friend Vec operator+(const Vec &a, const Vec &b) {
        Vec out;
        for (int i = 0; i < a.used_ && i < b.used_; i++) out.push(a.at_[i] + b.at_[i]);
        return out;
    }
    friend bool operator==(const Vec &a, const Vec &b) {
        if (a.used_ != b.used_) return false;
        for (int i = 0; i < a.used_; i++)
            if (!(a.at_[i] == b.at_[i])) return false;
        return true;
    }
    friend bool operator!=(const Vec &a, const Vec &b) { return !(a == b); }
    friend void swap(Vec &a, Vec &b) {
        Vec t = a;
        a = b;
        b = t;
    }
    friend int filled(const Vec &v) { return v.used_; }
};

template <class T>
class Box {
    T held_;

public:
    explicit Box(const T &v) : held_(v) {}
    friend bool operator<(const Box &a, const Box &b) { return a.held_ < b.held_; }
    friend const T &peek(const Box &b) { return b.held_; }
};

static void show(const Vec<int, 4> &v) {
    for (int i = 0; i < v.size(); i++) std::printf("%d ", v[i]);
    std::printf("| %d\n", filled(v));
}

int main() {
    Vec<int, 4> a, b;
    a.push(1), a.push(2), a.push(3);
    b.push(10), b.push(20), b.push(30);
    Vec<int, 4> c = a + b;
    show(c);
    std::printf("%d %d %d\n", a == b, a != b, c == a + b);
    swap(a, b);
    show(a);
    show(b);

    Vec<Cents, 2> m, n;
    m.push(Cents(5)), m.push(Cents(7));
    n.push(Cents(1)), n.push(Cents(2));
    Vec<Cents, 2> s = m + n;
    std::printf("%d %d | %d %d\n", s[0].v, s[1].v, filled(s), s == m);
    swap(m, n);
    std::printf("%d %d\n", m[0].v, n[1].v);

    Vec<double, 3> d, e;
    d.push(1.5), e.push(2.25);
    std::printf("%.2f %d\n", (d + e)[0], d != e);

    Box<int> x(3), y(8);
    Box<char> p('q');
    std::printf("%d %d %d %c\n", x < y, y < x, peek(x) + peek(y), peek(p));
    return 0;
}
