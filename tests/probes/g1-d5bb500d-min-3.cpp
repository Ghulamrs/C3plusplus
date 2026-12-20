#include <cstdio>
struct Walker {
    int x;
    template <class Visit> int each(Visit visit) const { return visit(x) + 100; }
    template <class Visit> int each(Visit visit) { return visit(x) + 200; }
};
static int same(int v) { return v; }
int main() {
    Walker w = { 1 };
    const Walker &cw = w;
    std::printf("%d %d\n", cw.each(same), w.each(same));
    return 0;
}
