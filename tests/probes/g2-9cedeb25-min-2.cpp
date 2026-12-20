#include <cstdio>
static int ctors, moves, copies, dtors;
struct Tok {
    int v;
    explicit Tok(int x) : v(x) { ctors++; }
    Tok(const Tok &o) : v(o.v) { copies++; }
    Tok(Tok &&o) : v(o.v) { o.v = -1; moves++; }
    ~Tok() { dtors++; }
};
int thrower(int x) {
    try {
        Tok t(x);
        if (t.v > 3) throw Tok(t.v);
        return 0;
    } catch (const Tok &e) {
        return e.v;
    }
}
int main() {
    int q = thrower(4);
    std::printf("%d n%d m%d c%d d%d\n", q, ctors, moves, copies, dtors);
    return 0;
}
