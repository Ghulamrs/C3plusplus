// A member function of a class template over the enumeration of a class nested in it: `_ZN1LIiE2mkENS0_1N1KE`, and with the
// class around it, a second mention, a pointer, a template argument and an enumeration two classes deep.
extern "C" int printf(const char *, ...);

template <class T> struct Id { T v; };

template <class T> struct L {
    struct N {
        enum K { A, B = 5 };
        K held;
        K own(K k) const { if (k == A) return held; return k; }
    };
    N mk(typename N::K k) { N n; n.held = k; return n; }
    typename N::K back(N n, typename N::K k, typename N::K *out) const { *out = k; return n.held; }
};

template <class T> struct Sized {
    struct N { enum K { A, B = 5 }; };
    int size(Id<typename N::K> i) const { return i.v + static_cast<int>(sizeof(T)); }
};

namespace ns {
template <class T, int I> struct Deep {
    struct M {
        struct N { enum class K : unsigned char { X = I, Y }; };
        T of(typename N::K k) const { return static_cast<T>(k); }
    };
    static int take(typename M::N::K a, typename M::N::K b) { return static_cast<int>(a) * 10 + static_cast<int>(b); }
};
}

template <class E> int show(E e) { return static_cast<int>(e) + 1; }

int main() {
    L<int> l;
    L<int>::N n = l.mk(L<int>::N::B);
    L<int>::N::K out = L<int>::N::A;
    const int back = l.back(n, L<int>::N::B, &out);
    printf("%d %d %d %d\n", n.held, back, out, n.own(L<int>::N::A));
    L<char> c;
    Sized<char> z;
    Id<Sized<char>::N::K> i;
    i.v = Sized<char>::N::B;
    printf("%d %d\n", z.size(i), show(c.mk(L<char>::N::B).held));
    typedef ns::Deep<int, 3>::M M;
    typedef M::N::K K;
    M m;
    printf("%d %d\n", m.of(K::Y), ns::Deep<int, 3>::take(K::X, K::Y));
    return 0;
}
