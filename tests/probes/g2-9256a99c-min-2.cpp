#include <cstdio>
#include <vector>
static int copies;
struct Cp { int v; Cp(int x) : v(x) {} Cp(const Cp &o) : v(o.v) { copies++; } };
int main() {
    std::vector<Cp> c;
    c = { Cp(1), Cp(2) };
    std::printf("%d c%d\n", (int)c.size(), copies);
    return 0;
}
