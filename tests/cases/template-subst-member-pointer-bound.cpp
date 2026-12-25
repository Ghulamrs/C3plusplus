// cx-m87ap: a type parameter bound to a pointer to a data member, its value applied by `.*` and `->*` alone; what copies one is the replay's.
extern "C" int printf(const char *, ...);
struct A { int a; double d; const int c; A(int x, double y, int z); };
A::A(int x, double y, int z) : a(x), d(y), c(z) {}
template <class P> int number(A &a, const A *q, P p) { return static_cast<int>(a.*p) * 10 + static_cast<int>(q->*p); }
template <class P> void put(A *a, P p, int v) { a->*p = v; }
template <class T, class P> int all(T *t, int n, P p) { int s = 0; for (int i = 0; i < n; i++) s += static_cast<int>(t[i].*p); return s; }
template <class T, class P> int allConst(T *t, int n, const P p) { int s = 0; for (int i = 0; i < n; i++) s += static_cast<int>(t[i].*p); return s; }
int main() {
    A a(3, 7.5, 9);
    printf("%d %d %d\n", number(a, &a, &A::a), number(a, &a, &A::d), number(a, &a, &A::c));
    put(&a, &A::a, 5); put(&a, &A::d, 6);
    printf("%d %d\n", a.a, static_cast<int>(a.d));
    A two[2] = { A(1, 2.5, 3), A(4, 5.5, 6) };
    printf("%d %d\n", all(two, 2, &A::a), all(two, 2, &A::d));
    printf("%d %d\n", allConst(two, 2, &A::a), allConst(two, 2, &A::d));
    return 0;
}
