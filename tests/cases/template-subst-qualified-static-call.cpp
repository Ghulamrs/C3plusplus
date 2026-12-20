#include <cstdio>

struct Rec { int a; const char *t; long n; };

struct Table {
    static int id(const char *p) { return p != 0 ? 5 : 0; }
    static long twice(long v) { return v * 2; }
};

class Typer {
public:
    template <class R> static int copied(const R &r) { return r.a + Table::id(r.t); }
};

template <class R> long scaled(const R &r) { return Table::twice(r.n) + Table::id(r.t); }

int main() {
    Rec r = {3, "x", 20};
    std::printf("%d %ld\n", Typer::copied(r), scaled(r));
    return 0;
}
