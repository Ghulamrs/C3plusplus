// A local moved from an xvalue of a class whose moves are trivial and which has a constructor template (m8r5e44): vector:135's
// `T keep(std::move(v))` over pair<int, int> - the implicit move, no template, chosen.
#include <stdio.h>
#include <utility>

template <class A, class B> struct Two {
    A a;
    B b;
    Two(const A &x, const B &y) : a(x), b(y) {}
    template <class U, class V> Two(const Two<U, V> &o) : a(o.a), b(o.b) {}
};

template <class T> struct Bag {
    int total;
    int n;
    void put(T &&v) {
        T keep(static_cast<T &&>(v));
        total += keep.a * 10 + keep.b;
        n++;
    }
    void putMoved(T &&v) {
        T keep(std::move(v));
        total += keep.a;
        n++;
    }
};

template <class T> struct Pairs {
    long long total;
    void put(T &&v) {
        T keep(std::move(v));
        total += keep.first + keep.second;
    }
};

int main() {
    Bag<Two<int, char> > a = { 0, 0 };
    a.put(Two<int, char>(3, 4));
    a.putMoved(Two<int, char>(5, 6));
    Bag<Two<long long, int> > c = { 0, 0 };
    c.put(Two<long long, int>(7, 8));
    Pairs<std::pair<int, long long> > b = { 0 };
    b.put(std::make_pair(5, 6LL));
    b.put(std::pair<int, long long>(7, 8));
    printf("%d %d %d %d %d\n", a.total, a.n, c.total, c.n, (int)b.total);
    return 0;
}
