// Member functions defined outside their class template under -templates=subst, made from the read of the definition: under the
// definition's own names for the class's parameters, bound by position and not by name (Swap's M is the class's N); one a member
// hides is the member ([temp.local]/7); a lambda's body and a local's bound read the same names.
extern "C" int printf(const char *, ...);

template <int N, int M> struct Swap {
    int v;
    int value() const;
    int lambda(int by) const;
    int sum(int n);
    static int fixed();
};
template <int M, int N> int Swap<M, N>::value() const { return M * 10 + N + v; }
template <int M, int N> int Swap<M, N>::lambda(int by) const { auto f = [](int x) { return x * 100 + M * 10 + N; }; return f(by); }
template <int M, int N> int Swap<M, N>::sum(int n) { int s = v; for (int i = 0; i < M; i++) s += n * N; return s; }
template <int A, int B> int Swap<A, B>::fixed() { const int k = A + 1; return k * 100 + B; }

template <class A, class B> struct Types { static int sizes(); static int cast(double d); };
template <class B, class A> int Types<B, A>::sizes() { return sizeof(B) * 10 + sizeof(A); }
template <class B, class A> int Types<B, A>::cast(double d) { return static_cast<int>(static_cast<B>(d) * 100) + static_cast<int>(static_cast<A>(d)); }

template <int N> struct Hidden {
    enum { M = N * 2 };
    static const int K = 30;
    int L;
    int f() const;
    int g() const;
    int h() const;
    int plain() const;
};
template <int M> int Hidden<M>::f() const { return M + 1; }
template <int K> int Hidden<K>::g() const { return K + 2; }
template <int L> int Hidden<L>::h() const { return L + 3; }
template <int Q> int Hidden<Q>::plain() const { return Q + 4; }

template <class T> struct Sized {
    enum { Q = sizeof(T) };
    struct In {
        enum { Q = sizeof(T) * 10 };
        int q() const;
        int inside() const { return Q; }
    };
    int q() const;
};
template <class T> int Sized<T>::In::q() const { return Q; }
template <class T> int Sized<T>::q() const { return Q; }

int main() {
    Swap<3, 7> s = { 1000 };
    Swap<7, 3> t = { 2000 };
    printf("%d %d %d %d\n", s.value(), s.lambda(5), s.sum(2), Swap<3, 7>::fixed());
    printf("%d %d %d %d\n", t.value(), t.lambda(5), t.sum(2), Swap<7, 3>::fixed());
    int one = Types<char, int>::sizes(), two = Types<int, char>::sizes();
    printf("%d %d %d %d\n", one, two, Types<int, double>::cast(2.5), Types<double, int>::cast(2.5));
    Hidden<4> h = { 50 };
    printf("%d %d %d %d\n", h.f(), h.g(), h.h(), h.plain());
    Sized<char> c;
    Sized<short>::In i;
    printf("%d %d %d\n", c.q(), i.q(), i.inside());
    return 0;
}
