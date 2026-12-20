#include <cstdio>
#include <new>
struct Both { int v; Both(int a = 3, int b = 4) : v(a * 10 + b) {} };
template <class T> T *place(void *raw) { return new (raw) T(); }
template <class T> T *fresh() { return new T(); }
template <class T> T *braced() { return new T{}; }
int main() {
    alignas(16) unsigned char raw[64];
    Both *b = place<Both>(raw);
    Both *c = fresh<Both>();
    Both *d = braced<Both>();
    int *e = fresh<int>();
    std::printf("%d %d %d %d\n", b->v, c->v, d->v, *e);
    return 0;
}
