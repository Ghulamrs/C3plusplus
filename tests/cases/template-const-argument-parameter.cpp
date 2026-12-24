// cx-mend10: `T p` with T = int *const loses its const in the function's type ([dcl.fct]/5): Itanium's names say Pi, cl's keep the Q.
extern "C" int printf(const char *, ...);
struct S { int v; };
template <class T> struct W {
    int get(T p, const S &s);
    int two(T p, T q);
    static int st(T p, S s);
    int k;
};
template <class T> int W<T>::get(T p, const S &s) { return *p + s.v; }
template <class T> int W<T>::two(T p, T q) { return *p + *q; }
template <class T> int W<T>::st(T p, S s) { return *p - s.v; }
int main() {
    int a = 3, b = 4;
    S s = { 7 };
    W<int *const> w = { 1 };
    W<int *> x = { 2 };
    printf("%d %d %d\n", w.get(&a, s), w.two(&a, &b), W<int *const>::st(&a, s));
    printf("%d %d %d\n", x.get(&b, s), x.two(&b, &b), W<int *>::st(&b, s));
    return 0;
}
