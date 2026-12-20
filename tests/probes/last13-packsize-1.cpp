#include <cstdio>
template <class... A> int count(A... a) { return sizeof...(A) * 10 + sizeof...(a); }
template <class R, class... A> int arity(R (*)(A...)) { return sizeof...(A); }
struct S { template <class... T> int n(T...) const { return sizeof...(T); } };
template <class X> struct W { template <class... T> int n(T...) const { return sizeof...(T) + sizeof(X); } };
int f0() { return 0; } int f2(int, char) { return 0; } int f3(int, char, long) { return 0; }
int main() {
    S s; W<char> w;
    std::printf("%d %d %d %d\n", count(), count(1), count(1, 2), count(1, 'a', 2.0));
    std::printf("%d %d %d\n", arity(f0), arity(f2), arity(f3));
    std::printf("%d %d %d\n", s.n(), s.n(1, 2), s.n(1, 2, 3, 4));
    std::printf("%d %d %d\n", w.n(), w.n(1, 2), w.n(1, 2, 3, 4));
    return 0;
}
