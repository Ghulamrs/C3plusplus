#include <cstdio>
#include <string>

struct Rec { int a; long b; };
struct Res { int a; long b; std::string tag; };

class Typer {
public:
    int run(const Rec &r) const {
        Res x = copied(r);
        return x.a + static_cast<int>(x.b) + static_cast<int>(x.tag.size());
    }
    template <class R> static Res copied(const R &r) {
        Res out;
        out.a = r.a;
        out.b = r.b * 2;
        out.tag.resize(2, 'm');
        return out;
    }
    template <class R> Res kept(const R &r) const {
        Res out;
        out.a = r.a + 1;
        out.b = r.b;
        out.tag.resize(3, 'k');
        return out;
    }
};

int main() {
    Typer t;
    Rec r = {3, 4};
    Res k = t.kept(r);
    std::printf("%d %d %ld %s\n", t.run(r), k.a, k.b, k.tag.c_str());
    return 0;
}
