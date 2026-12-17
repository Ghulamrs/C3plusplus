#include <cstdio>
#include <string>

struct Rec { int a; std::string s; };
struct Res { int a; std::string s; };

class Typer {
public:
    int run(const Rec &r) const { Res x = copied(r); return x.a + static_cast<int>(x.s.size()); }
    template <class R> static Res copied(const R &r) {
        Res out;
        out.a = r.a;
        out.s = r.s;
        return out;
    }
    template <class R> void keep(const R &r) { held.a = r.a * 2; held.s = r.s; }
    Res held;
};

int main() {
    Typer t;
    Rec r;
    r.a = 3;
    r.s = "abcd";
    t.keep(r);
    std::printf("%d %d %s\n", t.run(r), t.held.a, t.held.s.c_str());
    return 0;
}
