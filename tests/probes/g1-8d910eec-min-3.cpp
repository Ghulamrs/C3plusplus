#include <cstdio>
struct Effects { int reads; Effects() : reads(0) {} Effects(const Effects &o) : reads(o.reads) {} ~Effects() {} };
struct Wider : Effects { int more; Wider() : more(9) {} };
static Wider make(int v) { Wider w; w.reads = v; return w; }
int main() {
    Effects e;
    e = make(4);
    std::printf("%d\n", e.reads);
    return 0;
}
