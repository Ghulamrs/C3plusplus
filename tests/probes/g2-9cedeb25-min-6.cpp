#include <cstdio>
static int ctor, dtor;
struct Id { unsigned v; Id() : v(0) { ctor++; } ~Id() { dtor++; } };
namespace lib { struct Rec { unsigned n; }; Id adl(const Rec &r) { Id out; out.v = r.n + 1; return out; } }
template <class R> unsigned viaAdl(const R &r) { Id i = adl(r); return i.v; }
int main() {
    lib::Rec r; r.n = 5;
    unsigned a = viaAdl(r);
    std::printf("%u c%d d%d\n", a, ctor, dtor);
    return 0;
}
