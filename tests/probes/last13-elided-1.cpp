#include <cstdio>
static int ctor, copy, move_, dtor;
struct Res {
    int v;
    Res(int x) : v(x) { ctor++; }
    Res(const Res &o) : v(o.v) { copy++; }
    ~Res() { dtor++; }
};
struct Mv { int v; Mv(int x) : v(x) { ctor++; } Mv(Mv &&o) : v(o.v) { move_++; } ~Mv() { dtor++; } };
template <class E> struct Flow {
    E e;
    Res next(int b) const { Res out(b + (int)sizeof(E)); return out; }
    Res direct(int b) const { return Res(b); }
    Mv mv(int b) const { return Mv(b); }
    static Res stat(int b) { return Res(b * 2); }
    int walk(int a) { const Res s = next(a); Res t = direct(a); Res u = stat(a); Mv m = mv(a); Res w(next(a)); return s.v + t.v + u.v + m.v + w.v; }
};
int main() {
    { Flow<char> f; Flow<long> g; std::printf("%d %d\n", f.walk(3), g.walk(4)); }
    std::printf("made %d, copied %d moved %d, destroyed %d, live %d\n", ctor, copy, move_, dtor, ctor + copy + move_ - dtor);
    return 0;
}
