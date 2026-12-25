// A parameter const at its top level in a function template, a member of a class template and a member template, over pointers and
// pointers to members: the Microsoft ABI spells the const of what the binding makes a pointer (QEAH), as in a plain function.
struct A { int x; int f() const { return x; } };
template <class P> int tptr(const P p) { return *p; }
template <class T> int mem(const T *a, int T::*const p) { return a->*p; }
template <class T, class P> int gen(const T *a, const P p) { return a->*p; }
template <class T> int fix(T *const p, const T n) { return *p + n; }
template <class T> int arr(const T a[], T b[3]) { return a[0] + b[1]; }
template <class P> int plain(P p) { return *p; }
template <class T, class... R> int pack(T *const p, R... r) { return *p + (int)sizeof...(r); }
template <class T> struct Has { typedef T *ptr; };
template <class T> int dep(const typename Has<T>::ptr p, T) { return *p; }
template <class P> const P back(const P p, P *const q) { return *q ? p : *q; }
template <class T> struct C {
    int m(const T p) { return *p; }
    int n(T *const p, const T q) { return **p + *q; }
    static int s(const T p, int k = 0) { return *p + k; }
    C(const T p) : v(p) {}
    template <class U> int mt(const U u, T *const t) { return *u + **t; }
    template <class U> C(const U u, const T t) : v(t) { (void)u; }
    template <class U> static int st(const U u) { return *u; }
    T v;
};
struct O {
    template <class U> int mt(const U u, int *const t) { return *u + *t; }
    template <class U> O(const U u) : v(*u) {}
    int v;
};
template <class P> int late(const P p);
template <class P> int late(const P p) { return *p; }
int plainfn(int *const p, const int n) { return *p + n; }
extern "C" int printf(const char *, ...);
int main() {
    int k = 3, a[3] = { 1, 2, 3 };
    int *q = &k;
    A o;
    o.x = 4;
    int s = tptr(&k) + tptr<int *>(&k) + tptr<const int *>(&k) + mem(&o, &A::x) + gen(&o, &A::x) + fix(&k, 1) + arr(a, a) + plain(&k) + plain<int *const>(&k);
    s += pack(&k, 1, &k) + dep<int>(&k, 0) + *back(&k, &q) + late(&k) + plainfn(&k, 1);
    C<int *> c(&k), d(1, &k);
    s += c.m(&k) + c.n(&q, &k) + C<int *>::s(&k) + c.mt(&k, &q) + C<int *>::st(&k) + *d.v;
    O w(&k);
    s += w.mt(&k, &k) + w.v;
    printf("%d\n", s);
    return 0;
}
