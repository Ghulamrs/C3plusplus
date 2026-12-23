// [temp.local]/8: in a member's definition outside the class template, a member of a base that depends on no parameter hides the
// parameter of its name, that base's own bases' members too; a dependent base's member hides nothing.
extern "C" int printf(const char *, ...);

struct Root { enum { R = 70 }; };
struct B : Root { enum { M = 90 }; static const int K = 80; typedef double D; int v; };
template <int N> struct Dep { enum { M = 60, Q = 61 }; };

template <int N> struct S : B { static int n; static int f(); int g() const; static int h(); static int plain(); };
template <int M> int S<M>::n = M;
template <int M> int S<M>::f() { return M + 1; }
template <int K> int S<K>::g() const { return K + 2; }
template <int R> int S<R>::h() { return R + 3; }
template <int Q> int S<Q>::plain() { return Q + 4; }

template <int N> struct Over : Dep<N> { static int n; static int f(); };
template <int M> int Over<M>::n = M;
template <int Q> int Over<Q>::f() { return Q + 5; }

template <class T, int N> struct Typed : B { static int f(); static int g(int); };
template <class D, int A> int Typed<D, A>::f() { return sizeof(D) * 10 + A; }
template <class E, int v> int Typed<E, v>::g(int x) { return sizeof(E) * 10 + x; }

int main() {
    S<4> s;
    printf("%d %d %d %d %d\n", S<4>::n, S<4>::f(), s.g(), S<4>::h(), S<4>::plain());
    printf("%d %d\n", Over<4>::n, Over<4>::f());
    int f = Typed<char, 3>::f(), g = Typed<char, 3>::g(2);
    printf("%d %d\n", f, g);
    return 0;
}
