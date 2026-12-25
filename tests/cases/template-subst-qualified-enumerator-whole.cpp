// The whole form of template-subst-qualified-enumerator: one class with a nested class, a bound and a static over the enumerator.
// A class template's own enumerator named through its class - `B::k`, `B<N>::k`, a typedef of it, a nested class's, a base's -
// is value-dependent as the plain name is ([temp.dep.constexpr]/2): the instance's value, never the one the definition was read with.
extern "C" int printf(const char *, ...);

template <int V> struct Tag { enum { v = V }; };

template <int N> struct B {
    enum { k = N, two = 2 };
    enum Named { low = N, high = N + 5 };
    typedef B<N> Self;
    typedef B Injected;
    static constexpr int s = N * 3;
    struct In {
        enum { k = N * 100, own = N + 1 };
        int mine() const { return In::k + In::own; }
        int outer() const { return B::k + B<N>::two; }
    };
    static const int scaled = B::k * 7;
    int held[B::k];
    int f() const { return B::k; }
    int g() const { return B<N>::k + B::two; }
    int viaTypedef() const { return Self::k * 10 + Injected::k; }
    int nested() const { return In::k + B::In::own; }
    int named() const { return B::low + Named::high; }
    int data() const { return B::s + Self::s + scaled; }
    int local() const { const int twice = B::k * 2; return twice + 1; }
    int tag() const { return Tag<B::k>::v; }
    int size() const { return static_cast<int>(sizeof held / sizeof held[0]); }
    int chosen(int x) const {
        switch (x) {
            case B::k: return 1;
            case B::k + 1: return 2;
            default: return 3;
        }
    }
    int lambda() const { return [] { return B::k + 1; }(); }
    int out() const;
};
template <int N> int B<N>::out() const { return B::k + B<N>::In::k; }

// A bound over the parameter keeps its whole class to the replay: apart from B.
template <int N> struct Bounded {
    enum { k = N };
    int array() const { char a[Bounded::k + 1]; a[0] = 1; return static_cast<int>(sizeof a) + a[0]; }
};

template <class T> struct C {
    enum { k = sizeof(T), wide = sizeof(T) > 2 };
    int f() const { return C::k; }
    int g() const { return C<T>::k * 2 + C::wide; }
    int array() const { char a[k + 1]; a[0] = 1; return static_cast<int>(sizeof a) + a[0]; }
    int tag() const { return Tag<k>::v * 10 + Tag<C::k>::v; }
    int typed() const { Tag<k> t; return Tag<k>::v + static_cast<int>(sizeof t); }
};

template <int N> struct Base { enum { k = N + 40 }; static constexpr int s = N + 50; };
template <int N> struct Derived : Base<N> {
    enum { k = N };
    int own() const { return Derived::k; }
    int base() const { return Base<N>::k + Base<N>::s; }
};

template <int N> int outsideB() { return B<N>::k + B<N>::In::own; }
template <class T> int outsideC() { return C<T>::k; }

template <int N> void show() {
    B<N> b;
    typename B<N>::In in = typename B<N>::In();
    Derived<N> d;
    Bounded<N> bounded;
    printf("%d %d %d %d %d %d\n", b.f(), b.g(), b.viaTypedef(), b.nested(), b.named(), b.data());
    printf("%d %d %d %d %d %d %d\n", b.local(), bounded.array(), b.tag(), b.size(), b.chosen(N), b.chosen(N + 1), b.chosen(0));
    printf("%d %d %d %d\n", b.lambda(), b.out(), in.mine(), in.outer());
    printf("%d %d %d\n", d.own(), d.base(), outsideB<N>());
}

int main() {
    show<4>();
    show<9>();
    C<char> c;
    C<int> i;
    printf("%d %d %d %d\n", c.f(), c.g(), i.f(), i.g());
    printf("%d %d %d %d %d %d\n", c.array(), c.tag(), c.typed(), i.array(), i.tag(), i.typed());
    printf("%d %d\n", outsideC<char>(), outsideC<int>());
    return 0;
}
