#include <cstdio>
static int ctor, copy, dtor;
struct Id {
    unsigned v;
    Id() : v(0) { ctor++; }
    Id(const Id &o) : v(o.v) { copy++; }
    ~Id() { dtor++; }
};
struct Kind { unsigned n; };
struct Table {
    static Id id(const Kind *k) { Id out; out.v = k == 0 ? 0 : k->n * 3; return out; }
};
namespace N {
    Id make(unsigned a, unsigned b) { Id out; out.v = a + b; return out; }
}
struct Rec { const Kind *type; int serial; };
template <class R> unsigned twice(const R &r) {
    Id i = Table::id(r.type);
    return i.v * 2;
}
template <class R> unsigned direct(const R &r) {
    return Table::id(r.type).v + N::make(r.serial, 1).v;
}
template <class R> unsigned bound(const R &r) {
    const Id &i = Table::id(r.type);
    unsigned s = i.v;
    Id j;
    j = N::make(r.serial, s);
    return j.v;
}
int main() {
    Kind k; k.n = 5;
    Rec r; r.type = &k; r.serial = 9;
    unsigned a = twice(r);
    std::printf("%u c%d p%d d%d\n", a, ctor, copy, dtor);
    unsigned b = direct(r);
    std::printf("%u c%d p%d d%d\n", b, ctor, copy, dtor);
    unsigned c = bound(r);
    std::printf("%u c%d p%d d%d\n", c, ctor, copy, dtor);
    return 0;
}
