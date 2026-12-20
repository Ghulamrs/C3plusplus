#include <cstdio>
static int ctor, dtor;
struct Id { unsigned v; Id() : v(0) { ctor++; } ~Id() { dtor++; } };
static Id plain(unsigned n) { Id out; out.v = n * 3; return out; }
template <class R> unsigned viaPlain(const R &r) { Id i = plain(7u); return i.v + r.n; }
template <class R> unsigned viaDep(const R &r) { Id i = plain(r.n); return i.v; }
struct Rec { unsigned n; };
int main() {
    Rec r; r.n = 5;
    unsigned a = viaPlain(r);
    std::printf("%u c%d d%d\n", a, ctor, dtor);
    unsigned b = viaDep(r);
    std::printf("%u c%d d%d\n", b, ctor, dtor);
    return 0;
}
