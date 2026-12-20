#include <cstdio>
static int ctor, dtor;
struct Id { unsigned v; Id() : v(0) { ctor++; } ~Id() { dtor++; } };
struct Table { static Id id(unsigned n) { Id out; out.v = n * 3; return out; } };
namespace lib { struct Rec { unsigned n; }; Id adl(const Rec &r) { Id out; out.v = r.n + 1; return out; } }
static unsigned take(const Id &i) { return i.v; }
template <class R> unsigned viaAdl(const R &r) { Id i = adl(r); return i.v; }
template <class R> unsigned bound(const R &r) { const Id &i = Table::id(r.n); return i.v; }
template <class R> unsigned member(const R &r) { return Table::id(r.n).v; }
template <class R> unsigned arg(const R &r) { return take(Table::id(r.n)); }
template <class R> Id ret(const R &r) { return Table::id(r.n); }
template <class R> unsigned two(const R &r) { Id i = Table::id(r.n); Id j = Table::id(r.n + 1); return i.v + j.v; }
template <class R> unsigned scoped(const R &r) { unsigned s = 0; for (unsigned k = 0; k < 2; k++) { Id i = Table::id(r.n + k); s += i.v; } return s; }
int main() {
    lib::Rec r; r.n = 5;
    unsigned a = viaAdl(r);   std::printf("%u c%d d%d\n", a, ctor, dtor);
    unsigned b = bound(r);    std::printf("%u c%d d%d\n", b, ctor, dtor);
    unsigned c = member(r);   std::printf("%u c%d d%d\n", c, ctor, dtor);
    unsigned d = arg(r);      std::printf("%u c%d d%d\n", d, ctor, dtor);
    { Id e = ret(r);          std::printf("%u c%d d%d\n", e.v, ctor, dtor); }
    unsigned f = two(r);      std::printf("%u c%d d%d\n", f, ctor, dtor);
    unsigned g = scoped(r);   std::printf("%u c%d d%d\n", g, ctor, dtor);
    return 0;
}
