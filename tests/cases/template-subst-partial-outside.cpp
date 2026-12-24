// A partial specialization's members out of line under -templates=subst, each made from its read over the partial's own class:
// a constructor and a destructor, under its parameter names or others, overloads, and a primary never defined.
extern "C" int printf(const char *, ...);
template <class T, class U> struct Two { T a; U b; Two(T x, U y); int sum() const; };
template <class X, class Y> Two<X, Y>::Two(X x, Y y) : a(x), b(y) {}
template <class T, class U> int Two<T, U>::sum() const { return a + b; }
template <class T> struct Two<T, T *> { T a; T *b; Two(T x, T *y); ~Two(); int sum() const; int pick(int); T pick(T, T); };
template <class T> Two<T, T *>::Two(T x, T *y) : a(x), b(y) { *b = static_cast<T>(*b + 1); }
template <class Q> Two<Q, Q *>::~Two() { Q w = a; printf("~%d\n", static_cast<int>(w)); }
template <class T> int Two<T, T *>::sum() const { return a + *b; }
template <class W> int Two<W, W *>::pick(int k) { return k + static_cast<int>(sizeof(W)); }
template <class W> W Two<W, W *>::pick(W p, W q) { W r = p; return static_cast<W>(r + q + a); }
template <class T> struct Only;
template <class T> struct Only<T *> { T v; Only(T); T get(); };
template <class T> Only<T *>::Only(T x) : v(x) {}
template <class T> T Only<T *>::get() { return v; }
template <class T> struct Named { typedef T type; type v; type get(); };
template <class X> typename Named<X>::type Named<X>::get() { return v; }
int main() {
    Named<int> m = { 11 };
    int n = 4; char c = 5;
    Two<int, char> p(1, 2);
    Two<int, int *> q(3, &n);
    Two<char, char *> r(6, &c);
    Only<int *> o(9);
    const int p1 = q.pick(1), p2 = q.pick(1, 2), p3 = r.pick(1);
    printf("%d %d %d %d %d %d %d %d %d %d\n", p.sum(), q.sum(), r.sum(), p1, p2, p3, n, c, o.get(), m.get());
    return 0;
}
