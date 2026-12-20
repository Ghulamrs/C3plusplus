#include <cstdio>
#include <memory>
#include <new>
#include <string>
#include <vector>
int made = 0, gone = 0;
struct Tr { int v; Tr(int x = 0) : v(x) { ++made; } Tr(const Tr &o) : v(o.v) { ++made; } ~Tr() { ++gone; } };
static int bomb = 0;
static int fuse() { if (++bomb == 3) throw 3; return bomb; }
template <class T> struct Gen { T t; int n; Gen(T t = T(), int n = 9) : t(t), n(n) {} };
struct Thrower { Tr tr; int k; Thrower(Tr tr = Tr(8), int k = fuse()) : tr(tr), k(k) {} };
struct Tmpl { int v; template <class U = int> Tmpl(U u = U()) : v(static_cast<int>(u) + 4) {} };
struct Both { int v; Both(int a = 3, int b = 4) : v(a * 10 + b) {} };
template <class T> T *place(void *raw) { return new (raw) T(); }
template <class T> T *fresh() { return new T(); }
template <class T> T *braced() { return new T{}; }
int main() {
    {
        alignas(16) unsigned char raw[128];
        Both *b = place<Both>(raw);
        std::printf("%d\n", b->v);
        Gen<int> *g = fresh<Gen<int> >();
        Gen<std::string> *gs = fresh<Gen<std::string> >();
        Both *bb = braced<Both>();
        Tmpl *t = fresh<Tmpl>();
        std::printf("%d %d %d %d %d\n", g->t + g->n, (int)gs->t.size() + gs->n, bb->v, t->v, *fresh<int>());
        delete g; delete gs; delete bb; delete t;
        std::vector<Thrower> v;
        try { v.resize(4); } catch (int x) { std::printf("caught %d size=%d\n", x, (int)v.size()); }
        Thrower *th = place<Thrower>(raw);
        std::printf("%d %d\n", th->k, th->tr.v);
        th->~Thrower();
    }
    std::printf("live=%d\n", made - gone);
    return 0;
}
