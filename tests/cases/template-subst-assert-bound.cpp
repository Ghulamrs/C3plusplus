// [dcl.dcl]/4: a body's static_assert over the parameters is asserted under each binding by the one evaluator, and the body made.
#include <cstdio>
template <class T> int sized(T v) { static_assert(sizeof(T) >= 1 && sizeof(T) <= 8, "fits"); return static_cast<int>(sizeof(v)); }
template <int N> int counted() { static_assert(N > 0 && N % 2 == 0, "even"); return N / 2; }
template <class T, int N> struct Box {
    int both() const;
};
template <class T, int N> int Box<T, N>::both() const { enum { E = sizeof(T) * N }; static_assert(E >= N, "holds"); return E; }
template <class T> int local(T) { const int k = sizeof(T) + 1; static_assert(k > 1, "more"); return k; }
int main() {
    Box<char, 3> b;
    Box<short, 2> c;
    std::printf("%d %d %d %d\n", sized('a'), sized(2), counted<4>(), counted<10>());
    std::printf("%d %d %d %d\n", b.both(), c.both(), local('a'), local(1.5));
    return 0;
}
