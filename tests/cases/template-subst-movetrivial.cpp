// A local moved from an xvalue of a class whose moves are trivial and which has a constructor template (m8r5e44): vector:135's
// `T keep(std::move(v))` over pair<int, int> - the implicit move, no template, chosen.
#include <stdio.h>
#include <utility>

template <class A, class B> struct Two {
    A a;
    B b;
    Two() : a(), b() {}
    Two(const A &x, const B &y) : a(x), b(y) {}
    template <class U, class V> Two(const Two<U, V> &o) : a(o.a), b(o.b) {}
};

template <class T> struct Bag {
    T items[4];
    int n;
    Bag() : n(0) {}
    void put(T &&v) {
        T keep(static_cast<T &&>(v));
        items[n++] = keep;
    }
    void putMoved(T &&v) {
        T keep(std::move(v));
        items[n++] = keep;
    }
};

int main() {
    Bag<Two<int, char> > a;
    a.put(Two<int, char>(3, 'x'));
    a.putMoved(Two<int, char>(4, 'y'));
    Bag<std::pair<int, long long> > b;
    b.put(std::make_pair(5, 6LL));
    b.putMoved(std::pair<int, long long>(7, 8));
    printf("%d %c %d %c\n", a.items[0].a, a.items[0].b, a.items[1].a, a.items[1].b);
    printf("%d %d %d %d %d\n", b.items[0].first, (int)b.items[0].second, b.items[1].first, (int)b.items[1].second, a.n + b.n);
    return 0;
}
