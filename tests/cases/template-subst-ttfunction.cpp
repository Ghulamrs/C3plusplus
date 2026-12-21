// M8.6 round 13: a function template over a template template parameter, made from the read under -templates=subst - its
// stand-in `$TT<i>` bound to the class template as a class's is (slice 3s): through a reference, a pointer, by value, nested,
// two of them, beside a type parameter, and the same with its arguments written out.
extern "C" int printf(const char *, ...);

template <class T> struct Box { T v; };
template <class T> struct Cell { T v; T w; };

template <template <class> class C> int peek(const C<int> &x) { return x.v; }
template <template <class> class C, class T> T peek2(const C<T> &x) { return x.v; }
template <template <class> class C> int viaPointer(const C<int> *p) { return p->v * 10; }
template <template <class> class C> int byValue(C<int> x) { x.v += 1; return x.v; }
template <template <class> class C> int deep(const C<C<int> > &x) { return x.v.v; }
template <template <class> class C, template <class> class D> int both(const C<int> &x, const D<int> &y) { return x.v * 100 + y.v; }
template <template <class> class C, class T> void store(C<T> &x, T t) { x.v = t; }
template <template <class> class C> int sizeOf() { return (int)sizeof(C<char>); }

int main() {
    Box<int> b; b.v = 3;
    Cell<int> c; c.v = 4; c.w = 0;
    Box<double> d; d.v = 2.5;
    Box<Box<int> > bb; bb.v.v = 6;
    store(b, 9);
    printf("%d %d %g %d\n", peek(b), peek(c), peek2(d), viaPointer(&c));
    printf("%d %d %d %d\n", byValue(b), b.v, deep(bb), both(b, c));
    printf("%d %d %d\n", peek<Box>(b), both<Cell, Box>(c, b), sizeOf<Cell>() + sizeOf<Box>());
    return 0;
}
