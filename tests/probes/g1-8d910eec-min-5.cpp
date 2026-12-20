#include <cstdio>
struct Effects { int reads; Effects() : reads(0) {} };
struct Wider : Effects { int more; Wider() : more(9) {} };
static Wider make(int v) { Wider w; w.reads = v; return w; }
template <class Fn> int build(Fn effectsOf) {
    Effects e;
    e = effectsOf(4);
    return e.reads;
}
int main() {
    std::printf("%d\n", build(make));
    return 0;
}
