// A local built from the class result of a call the binding chooses is that result ([class.copy]/31), destroyed once:
// a qualified call, one found by its argument's namespace, and a member call on a bound object.
#include <cstdio>

static int made, gone;

namespace lib {
struct Id {
    unsigned v;
    Id() : v(0) { made++; }
    ~Id() { gone++; }
};
struct Rec {
    unsigned n;
    Id own() const { Id out; out.v = n + 1; return out; }
};
Id idOf(const Rec &r) { Id out; out.v = r.n * 2; return out; }
}

struct Table {
    static lib::Id id(unsigned n) { lib::Id out; out.v = n * 3; return out; }
};

template <class R> unsigned qualified(const R &r) { lib::Id i = Table::id(r.n); return i.v; }
template <class R> unsigned found(const R &r) { lib::Id i = idOf(r); return i.v; }
template <class R> unsigned member(const R &r) { lib::Id i = r.own(); return i.v; }

int main() {
    lib::Rec r;
    r.n = 5;
    const unsigned a = qualified(r), b = found(r), c = member(r);
    std::printf("%u %u %u made %d gone %d\n", a, b, c, made, gone);
    return 0;
}
