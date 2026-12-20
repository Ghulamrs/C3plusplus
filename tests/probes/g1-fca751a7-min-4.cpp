#include <cstdio>
#include <new>
int made = 0, gone = 0;
struct Tr { int v; Tr(int x = 0) : v(x) { ++made; } Tr(const Tr &o) : v(o.v) { ++made; } ~Tr() { ++gone; } };
struct Thrower { Tr tr; int k; Thrower(Tr tr = Tr(8), int k = 2) : tr(tr), k(k) {} };
template <class T> T *place(void *raw) { return new (raw) T(); }
int main() {
    alignas(16) unsigned char raw[64];
    Thrower *th = place<Thrower>(raw);
    std::printf("%d %d\n", th->k, th->tr.v);
    th->~Thrower();
    std::printf("live=%d\n", made - gone);
    return 0;
}
