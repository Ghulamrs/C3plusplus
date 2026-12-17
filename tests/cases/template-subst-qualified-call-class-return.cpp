#include <cstdio>

struct Id {
    unsigned v;
};

struct Kind {
    unsigned n;
};

struct Table {
    static Id id(const Kind *k) { Id out; out.v = k == 0 ? 0 : k->n * 3; return out; }
};

struct Rec {
    const Kind *type;
    int serial;
};

struct Res {
    Id type;
    int serial;
};

struct Typer {
    template <class R> static Res copied(const R &r) {
        Res out;
        out.type = Table::id(r.type);
        out.serial = r.serial;
        return out;
    }
};

template <class R> unsigned twice(const R &r) {
    Id i = Table::id(r.type);
    return i.v * 2;
}

int main() {
    Kind k;
    k.n = 5;
    Rec r;
    r.type = &k;
    r.serial = 9;
    Res a = Typer::copied(r);
    std::printf("%u %d %u\n", a.type.v, a.serial, twice(r));
    return 0;
}
