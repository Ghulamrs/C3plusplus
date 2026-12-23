// A class's enumerator over a template parameter as a template argument in a member body, `Tag<k + 1>`, and in a nested class's
// own enumeration: each instance's value, two classes' enumerators of one name kept apart.
extern "C" int printf(const char *, ...);

template <int V> struct Tag { enum { v = V }; int at[V + 1]; int get() const; };
template <int V> int Tag<V>::get() const { return V * 3; }
template <unsigned char V> struct Small { static const int v = V; };
template <bool B, int V> struct Pick { static const int v = B ? V : -V; };

template <int N> struct First {
    enum { k = N, next = N + 1 };
    int plain() const { return Tag<k>::v; }
    int sum() const { return Tag<k + next>::v + Tag<First::k * 2>::v; }
    int typed() const { Tag<k> t; return static_cast<int>(sizeof t / sizeof(int)) + t.get(); }
    int small() const { return Small<k>::v; }
    int pick() const { return Pick<(k > 4), next>::v; }
    int local() const { enum { k = 50 }; return Tag<k>::v; }
};

// The same names and another value.
template <int N> struct Second {
    enum { k = N * 10, next = N + 2 };
    int plain() const { return Tag<k>::v; }
    int sum() const { return Tag<k + next>::v + Tag<Second::k * 2>::v; }
    int typed() const { Tag<k> t; return static_cast<int>(sizeof t / sizeof(int)) + t.get(); }
};

template <class T> struct Sized {
    enum { k = sizeof(T), wide = sizeof(T) > 2 };
    int f() const { return Tag<k>::v * 10 + Tag<Sized::k + wide>::v; }
};

template <int N> struct Outer {
    enum { k = N };
    struct In {
        enum { k = N * 100, own = N + 1 };
        struct Deep { enum { d = N + 7 }; int f() const { return d; } };
        int mine() const { return k + own; }
        int through() const { return Tag<k + own>::v; }
        int outer() const { return Tag<Outer::k>::v; }
    };
    int nested() const { return In::k + In::own; }
};

template <int N> void show() {
    First<N> a;
    Second<N> b;
    typename Outer<N>::In in;
    typename Outer<N>::In::Deep deep;
    Outer<N> out;
    printf("%d %d %d %d %d %d\n", a.plain(), a.sum(), a.typed(), a.small(), a.pick(), a.local());
    printf("%d %d %d\n", b.plain(), b.sum(), b.typed());
    printf("%d %d %d %d %d\n", in.mine(), in.through(), in.outer(), deep.f(), out.nested());
}

int main() {
    show<4>();
    show<7>();
    Sized<char> c;
    Sized<int> i;
    printf("%d %d\n", c.f(), i.f());
    return 0;
}
