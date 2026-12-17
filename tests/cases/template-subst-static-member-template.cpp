#include <cstdio>

struct Rec { int a; long b; };
struct Res { int a; long b; };

class Typer {
public:
    int run(const Rec &r) const { return copied(r).a + static_cast<int>(copied(r).b) + twice(r.b); }
    template <class R> static Res copied(const R &r) {
        Res out;
        out.a = r.a * 2;
        out.b = r.b + 10;
        return out;
    }
private:
    template <class T> static int twice(T v) { return static_cast<int>(v * 2); }
};

int main() {
    Typer t;
    Rec r = {3, 4};
    Res s = Typer::copied(r);
    std::printf("%d %d %ld\n", t.run(r), s.a, s.b);
    return 0;
}
