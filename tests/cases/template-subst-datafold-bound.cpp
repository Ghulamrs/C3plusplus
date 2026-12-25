// The first form of template-subst-datafold, its arrays bounded by the class's own parameter.
// An out-of-line static data member's initialiser under -templates=subst, folded from its read: `T(v)`, `T()`, `sizeof(T)`,
// a floating literal, a null pointer, braced lists, `[N]`, a nested class's member, parameters named otherwise and bound by
// position - and beside each a neighbour the fold must not take (a cast that changes the value, a floating quotient).
extern "C" int printf(const char *, ...);

struct Pod { int a; double b; };
template <class T, int N> struct S {
    static T zero, two, sum;
    static const T fixed;
    static int size;
    static double half, tenth, neg;
    static T *none;
    static T some[N];
    static int three[3];
    static Pod pod;
    static T wraps, quotient;
};
template <class T, int N> T S<T, N>::zero = T();
template <class T, int N> T S<T, N>::two = T(2);
template <class T, int N> T S<T, N>::sum = T(N) + 1;
template <class T, int N> const T S<T, N>::fixed = -T(3) * 2;
template <class T, int N> int S<T, N>::size = sizeof(T) * N;
template <class T, int N> double S<T, N>::half = 2.5;
template <class T, int N> double S<T, N>::tenth = 0.1;
template <class T, int N> double S<T, N>::neg = -1.5 * N;
template <class T, int N> T *S<T, N>::none = 0;
template <class T, int N> T S<T, N>::some[N] = { T(1), N, };
template <class T, int N> int S<T, N>::three[3] = { sizeof(T), N * 2, -N };
template <class T, int N> Pod S<T, N>::pod = { N, 7 };
template <class T, int N> T S<T, N>::wraps = T(300);
template <class T, int N> T S<T, N>::quotient = T(N) / 2;

// The definition's own names, crosswise.
template <class A, class B, int N> struct Two { static int first, second; static B row[N]; };
template <class B, class A, int M> int Two<B, A, M>::first = sizeof(B) * 10 + M;
template <class B, class A, int M> int Two<B, A, M>::second = sizeof(A) * 10 + M;
template <class B, class A, int M> A Two<B, A, M>::row[M] = { A(1), A(M) };

template <class T> struct Outer { struct In { struct Deep { static T count; static int size; }; }; };
template <class T> T Outer<T>::In::Deep::count = T(4) + 1;
template <class T> int Outer<T>::In::Deep::size = sizeof(T);

#define SHOW(X) \
    printf("%d %d %d %d %d\n", (int)X::zero, (int)X::two, (int)X::sum, (int)*&X::fixed, X::size); \
    printf("%g %g %g %d\n", X::half, X::tenth, X::neg, X::none == 0); \
    printf("%d %d %d %d %d\n", (int)X::some[0], (int)X::some[1], X::three[0], X::three[1], X::three[2]); \
    printf("%d %g %d %g\n", X::pod.a, X::pod.b, (int)X::wraps, (double)X::quotient)

int main() {
    typedef S<int, 3> I;
    typedef S<double, 5> D;
    typedef S<signed char, 2> C;
    typedef S<unsigned short, 4> U;
    SHOW(I);
    SHOW(D);
    SHOW(C);
    SHOW(U);
    typedef Two<char, short, 3> R;
    printf("%d %d %d %d %d\n", R::first, R::second, R::row[0], R::row[1], R::row[2]);
    printf("%d %d %g\n", Outer<int>::In::Deep::count, Outer<short>::In::Deep::size, Outer<double>::In::Deep::count);
    return 0;
}
