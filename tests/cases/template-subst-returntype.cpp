// Function templates whose return type the read leaves dependent, made from the read under -templates=subst: an
// enable_if's member type, a trailing decltype over the parameters, and a reference returned through each.
extern "C" int printf(const char *, ...);

template <bool C, class T = void> struct EnableIf {};
template <class T> struct EnableIf<true, T> { typedef T type; };

template <class T> typename EnableIf<(sizeof(T) <= 4), T>::type twice(T x) { return x + x; }
template <class T> typename EnableIf<(sizeof(T) > 4), T>::type twice(T x) { return x * 3; }

template <class T> typename EnableIf<(sizeof(T) <= 4), T &>::type bump(T &x) { x += 1; return x; }

template <class A, class B> auto sum(A a, B b) -> decltype(a + b) { return a + b; }
template <class A> auto first(A *p, int n) -> decltype(p[0]) { return p[n - 1]; }

int main() {
    int i = 5;
    long long w = 7;
    printf("%d %lld\n", twice(i), twice(w));
    bump(i) += 10;
    printf("%d\n", i);
    printf("%lld %d\n", sum(w, 2), static_cast<int>(sum(1.5, 2.5)));
    int v[3] = { 4, 8, 9 };
    first(v, 2) = 20;
    printf("%d %d\n", v[1], first(v, 3));
    return 0;
}
