#include <cstdio>
struct Der { int b, d; Der(int x, int y = 2) : b(x), d(y) {} };
template <class T> struct Maker {
    template <class A> T *one(A a) { return new T(a); }
};
int main() {
    Maker<Der> m;
    Der *d = m.one(7);
    std::printf("%d %d\n", d->b, d->d);
    delete d;
    return 0;
}
