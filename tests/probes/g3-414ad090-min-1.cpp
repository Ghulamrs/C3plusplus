#include <cstdio>
struct Der { int a; long b; Der(int x, long y) : a(x), b(y) {} };
struct Pool {
    template <class U, class... A> U *as(A... a) { return new U(a...); }
};
int main() {
    Pool p;
    Der *d = p.as<Der>(4, 5L);
    std::printf("%d %ld\n", d->a, d->b);
    delete d;
    return 0;
}
