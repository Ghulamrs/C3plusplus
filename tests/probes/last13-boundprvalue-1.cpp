#include <cstdio>
#include <vector>
static int ctor, copy, dtor;
struct V { int v; V(int x = 4) : v(x) { ctor++; } V(const V &o) : v(o.v) { copy++; } ~V() { dtor++; } };
struct Box { int a; long b; Box(const int &x, const long &y) : a(x), b(y) {} };
template <class E> int tally(E n) {
    std::vector<E> post(n, -1);
    std::vector<V> vs(n, V(2));
    std::vector<V> ws(n);
    Box bx(3, 4L); Box by(n, 9);
    int sum = 0;
    for (int i = 0; i < n; i++) sum += post[i] + vs[i].v + ws[i].v;
    return sum + bx.a + (int)bx.b + by.a + (int)by.b;
}
int main() {
    int a = tally(5), b = tally<short>(7);
    std::printf("%d %d live %d\n", a, b, ctor + copy - dtor);
    return 0;
}
