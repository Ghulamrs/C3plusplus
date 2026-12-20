#include <cstdio>
static int ctor, dtor;
struct Id { unsigned v; Id() : v(0) { ctor++; } ~Id() { dtor++; } };
struct Table {
    static Id id(unsigned n) { Id out; out.v = n * 3; return out; }
};
struct Rec { unsigned n; };
template <class R> unsigned twice(const R &r) { Id i = Table::id(r.n); return i.v * 2; }
int main() {
    Rec r; r.n = 5;
    unsigned t = twice(r);
    std::printf("%u c%d d%d\n", t, ctor, dtor);
    return 0;
}
