#include <cstdio>
static int moves, copies, dtors;
struct Tok {
    int v;
    explicit Tok(int x) : v(x) {}
    Tok(const Tok &o) : v(o.v) { copies++; }
    Tok(Tok &&o) : v(o.v) { o.v = -1; moves++; }
    ~Tok() { dtors++; }
    operator int() const { return v; }
};
struct Make {
    static Tok tok(int x) { return Tok(x); }
    static Tok named(int x) { Tok t(x); t.v++; return t; }
};
int take(Tok t) { return t.v * 3; }
int ref(const Tok &t) { return t.v * 5; }
template <class R> int pass(const R &r) {
    int a = take(Make::tok(r.x));
    int b = ref(Make::named(r.x));
    int c = Make::tok(r.x + 2);
    return a + b + c;
}
template <class R> int thrower(const R &r) {
    try {
        Tok t = Make::named(r.x);
        if (t.v > 3) throw Tok(t.v);
        return 0;
    } catch (const Tok &e) {
        return e.v;
    }
}
struct In { int x; };
int main() {
    In r; r.x = 4;
    int p = pass(r);
    std::printf("%d m%d c%d d%d\n", p, moves, copies, dtors);
    int q = thrower(r);
    std::printf("%d d%d\n", q, dtors);
    return 0;
}
