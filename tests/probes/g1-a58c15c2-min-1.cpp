#include <cstdio>
struct Res { int a; Res() : a(0) {} Res(const Res &o) : a(o.a) {} ~Res() {} };
struct Wider : Res { int more; Wider() : more(4) {} };
static Res sliced(int x) { Wider w; w.a = x + 7; return w; }
int main() {
    Res e = sliced(3);
    std::printf("%d\n", e.a);
    return 0;
}
