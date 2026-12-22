// [temp.local]/7, [basic.lookup.unqual]/8: in a member's definition outside the class template, a member of the class, or of
// the class around it, hides the parameter of its name; any other name is still the parameter (cx-m87e, mended cx-m87g).
extern "C" int printf(const char *, ...);

template <int N> struct Hides { enum { M = 50 }; static int n; static int f(); int g() const; };
template <int M> int Hides<M>::n = M + 1;
template <int M> int Hides<M>::f() { return M + 2; }
template <int M> int Hides<M>::g() const { return M + 3; }

template <int N> struct Named { static const int K = 20; static int n; static int f(int); };
template <int K> int Named<K>::n = K * 2;
template <int K> int Named<K>::f(int x) { return K + x; }

template <class T, int N> struct Typed { typedef double U; static int n; static int f(); };
template <class U, int M> int Typed<U, M>::n = sizeof(U) + M;
template <class U, int M> int Typed<U, M>::f() { return sizeof(U) * M; }

template <int N> struct Plain { static int n; static int f(); };
template <int M> int Plain<M>::n = M + 1;
template <int M> int Plain<M>::f() { return M + 2; }

template <int N> struct Around { enum { Q = 70 }; struct In { static int k; static int g(); }; };
template <int Q> int Around<Q>::In::k = Q;
template <int Q> int Around<Q>::In::g() { return Q + 1; }

template <int N> struct Bounds {
    static const int L = 3;
    int M;
    struct K { int v[2]; };
    static int a[3];
    static int s;
    static int f(int (*)[3]);
    int h();
};
template <int L> int Bounds<L>::a[L] = { L, L + 1 };
template <int L> int Bounds<L>::f(int (*p)[L]) { return (*p)[0] + L; }
template <int M> int Bounds<M>::h() { M = 6; return M; }
template <int K> int Bounds<K>::s = sizeof(K);

int main() {
    Hides<7> h;
    printf("%d %d %d\n", Hides<7>::n, Hides<7>::f(), h.g());
    printf("%d %d\n", Named<7>::n, Named<7>::f(1));
    printf("%d %d\n", Typed<char, 3>::n, Typed<char, 3>::f());
    printf("%d %d\n", Plain<7>::n, Plain<7>::f());
    printf("%d %d\n", Around<4>::In::k, Around<4>::In::g());
    Bounds<8> b;
    printf("%d %d %d %d %d\n", Bounds<8>::a[0], Bounds<8>::a[1], Bounds<8>::f(&Bounds<8>::a), b.h(), Bounds<8>::s);
    return 0;
}
