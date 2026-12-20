#include <cstdio>
struct Tok {
    int v;
    explicit Tok(int x) : v(x) {}
    ~Tok() {}
};
struct Make {
    static Tok tok(int x) { return Tok(x); }
};
template <class R> int thrower(const R &r) {
    try {
        throw Make::tok(r.x);
    } catch (const Tok &e) {
        return e.v;
    }
}
struct In { int x; };
int main() {
    In r; r.x = 4;
    std::printf("%d\n", thrower(r));
    return 0;
}
