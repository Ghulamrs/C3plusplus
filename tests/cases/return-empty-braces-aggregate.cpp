// `return {};` of an aggregate with a class member: value-initialised in the caller's object - the scalars zeroed, the
// member built by its default constructor - and destroyed once by the caller.
#include <cstdio>
#include <string>

static int alive = 0;
struct Counted {
    int v;
    Counted() : v(5) { alive++; }
    Counted(const Counted &o) : v(o.v) { alive++; }
    ~Counted() { alive--; }
};
struct Rendered { std::string text; bool a, b; };
struct Box { int n; Counted c; long w; };

Rendered pick(int k) {
    if (k == 1) return { "one", true, false };
    return {};
}
Box make(bool full) {
    if (full) return { 7, Counted(), 9 };
    return {};
}

int main() {
    Rendered r = pick(0), s = pick(1);
    std::printf("[%s] %d %d [%s] %d\n", r.text.c_str(), (int)r.a, (int)r.b, s.text.c_str(), (int)s.a);
    {
        Box e = make(false), f = make(true);
        std::printf("%d %d %ld | %d %d %ld | %d\n", e.n, e.c.v, e.w, f.n, f.c.v, f.w, alive);
    }
    std::printf("%d\n", alive);
    return 0;
}
