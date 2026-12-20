// a54f0cde: a functional cast to a class, `T(x, y)`, is read as a cast and replayed as the constructor call it became;
// -check=templates counts the two as the same shape, and the .templates record holds that count.
#include <cstdio>
struct Pair {
    int a, b;
    Pair(int x, int y) : a(x), b(y) {}
};
template <class T, class A, class B> T make(A x, B y) { return T(x, y); }
int main() {
    Pair p = make<Pair, int, long>(3, 4L);
    std::printf("%d %d\n", p.a, p.b);
    return 0;
}
