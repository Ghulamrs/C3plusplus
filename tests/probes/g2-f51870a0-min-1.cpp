#include <cstdio>
static int ctor, dtor;
struct Id { int v; Id(int x) : v(x) { ctor++; } ~Id() { dtor++; } };
struct Group { int n; Id make() const { Id i(n); return i; } };
template <class G> int viaBound(const G &g) { Id i = g.make(); return i.v; }
int main() {
    Group g; g.n = 4;
    int c = viaBound(g);
    std::printf("%d c%d d%d\n", c, ctor, dtor);
    return 0;
}
