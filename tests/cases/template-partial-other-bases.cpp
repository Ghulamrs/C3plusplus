// [temp.local]/8: a partial specialization's member out of line has its parameter names hidden by its own bases' members, not by the
// primary's: Q is a parameter in One<Q *>, whose class has no base, though the primary's base declares a Q.
extern "C" int printf(const char *, ...);
struct A { enum { Q = 5 }; typedef char W; };
struct C { enum { K = 50 }; typedef short W; };
template <class T> struct One : A { T a; One(T); int f(); };
template <class T> struct One<T *> { T *a; One(T *); int f(); };
template <class T> struct One<T &> : C { T &a; One(T &); int f(); };
template <class Q> One<Q *>::One(Q *x) : a(x) { Q w = *x; *a = static_cast<Q>(w + 1); }
template <class W> int One<W *>::f() { W w = *a; return static_cast<int>(sizeof(W)) + static_cast<int>(w); }
template <class V> One<V &>::One(V &x) : a(x) { V w = 70; a = w; }
template <class K> int One<K &>::f() { return K + static_cast<int>(a); }
int main() {
    int n = 3; long m = 4;
    One<int *> p(&n); One<long &> r(m);
    printf("%d %d %d %d\n", p.f(), r.f(), n, static_cast<int>(m));
    return 0;
}
