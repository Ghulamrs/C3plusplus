// An aggregate's class member initialised by `T(o)` where o's explicit conversion function makes the T: the conversion
// is called, its result copied into the member, and the temporary destroyed once - in a declaration and in a return.
#include <cstdio>
#include <string>

static int alive = 0;
struct Tracked {
    std::string s;
    explicit Tracked(const std::string &v) : s(v) { alive++; }
    Tracked(const Tracked &o) : s(o.s) { alive++; }
    ~Tracked() { alive--; }
};
struct Name {
    const char *p;
    explicit operator std::string() const { return std::string(p); }
    explicit operator Tracked() const { return Tracked(std::string(p) + "!"); }
};
struct Rendered { std::string text; bool reg; };
struct Held { Tracked t; int k; };

Rendered render(Name n) { return { std::string(n), n.p[0] == 'x' }; }

int main() {
    Name a{ "xmm0" }, b{ "rax" };
    Rendered r = render(a), s = render(b);
    Rendered q = { std::string(b), true };
    {
        Held h = { Tracked(a), 3 };
        std::printf("%s %d %s %d %s %d | %s %d %d\n", r.text.c_str(), (int)r.reg, s.text.c_str(), (int)s.reg, q.text.c_str(),
                    (int)q.reg, h.t.s.c_str(), h.k, alive);
    }
    std::printf("%d\n", alive);
    return 0;
}
