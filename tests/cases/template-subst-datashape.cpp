// Out-of-line static data definitions under -templates=subst, made or replayed by what the declaration's read holds: the
// written type over the definition's parameters against the member's (a pointer, a const, two words, arrays),
// an initialiser the read keeps or not, and one over parameters the class names otherwise (`Swapped`), which replays.
extern "C" int printf(const char *, ...);

struct Pod { int a, b; };
template <class T, int N> struct S {
    static int n;
    static T t;
    static const T c;
    static T *p;
    static unsigned long long wide;
    static int arr[2];
    static const char *s;
    static Pod pod;
    static T many[3];
    static int neg;
    static T made;
    static const char *const fixed;
};
template <class T, int N> int S<T, N>::n = N + 1;
template <class T, int N> T S<T, N>::t = 7;
template <class T, int N> const T S<T, N>::c = 9;
template <class T, int N> T *S<T, N>::p;
template <class T, int N> unsigned long long S<T, N>::wide = 5;
template <class T, int N> int S<T, N>::arr[2] = { 3, N };
template <class T, int N> const char *S<T, N>::s = "abc";
template <class T, int N> Pod S<T, N>::pod = { 4, 5 };
template <class T, int N> T S<T, N>::many[3];
template <class T, int N> int S<T, N>::neg = -N * 2;
template <class T, int N> T S<T, N>::made = T();
template <class T, int N> const char *const S<T, N>::fixed = "x";

template <int N, int M> struct Swapped { static int n; };
template <int M, int N> int Swapped<M, N>::n = M * 10 + N;

int main() {
    typedef S<int, 3> X;
    typedef S<short, 2> Y;
    printf("%d %d %d %d %d\n", X::n, X::t, X::c, X::p == 0, (int)X::wide);
    printf("%d %d %s %d %d\n", X::arr[0], X::arr[1], X::s, X::pod.a, X::pod.b);
    X::many[2] = 6;
    printf("%d %d %d %d %s\n", (int)sizeof(X::many), X::many[2], X::neg, X::made, X::fixed);
    printf("%d %d %d %d %d\n", Y::n, Y::t, Y::c, (int)sizeof(Y::many), Y::neg);
    printf("%d %d\n", Swapped<1, 2>::n, Swapped<2, 1>::n);
    return 0;
}
