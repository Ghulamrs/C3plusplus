#include <cstdio>
static int ctor, dtor;
struct Id { unsigned v; Id() : v(0) { ctor++; } ~Id() { dtor++; } };
struct Plain { unsigned v; unsigned w; };
struct Kind { unsigned n; };
struct Table {
    static Id id(const Kind *k) { Id out; out.v = k == 0 ? 0 : k->n * 3; return out; }
    static Plain plain(const Kind *k, unsigned m) { Plain p = { k->n, m }; return p; }
    static Id none() { return Id(); }
};
namespace reg { Plain both(unsigned a, unsigned b) { Plain p = { a, b }; return p; } }
struct Rec { const Kind *type; int serial; };
struct Res { Plain type; int serial; };
struct Typer {
    template <class R> static Res copied(const R &r) {
        Res out;
        out.type = Table::plain(r.type, 7u);
        out.serial = r.serial;
        return out;
    }
};
template <class R> unsigned twice(const R &r) { Id i = Table::id(r.type); return i.v * 2; }
template <class R> unsigned drop(const R &r) { Table::id(r.type); Table::none(); return (unsigned)r.serial; }
template <class R> unsigned pl(const R &r) { Plain p = reg::both(r.type->n, (unsigned)r.serial); Plain q = Table::plain(r.type, p.w); return p.v + q.w * 10; }
int main() {
    Kind k; k.n = 5;
    Rec r; r.type = &k; r.serial = 9;
    Res a = Typer::copied(r);
    unsigned t = twice(r);
    std::printf("%u %u %d %u c%d d%d\n", a.type.v, a.type.w, a.serial, t, ctor, dtor);
    unsigned d = drop(r);
    std::printf("%u %u c%d d%d\n", d, pl(r), ctor, dtor);
    return 0;
}
