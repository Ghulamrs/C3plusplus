#include <cstdio>
#include <memory>
static int gone;
struct Pass { int w; Pass(int x = 1) : w(x) {} virtual ~Pass() { gone++; } virtual int run() const { return w; } };
struct Two : Pass { Two() : Pass(2) {} int run() const { return w * 10; } };
struct Group {
    int sum;
    std::unique_ptr<Pass> last;
    Group() : sum(0) {}
    void add(std::unique_ptr<Pass> p) { sum += p->run(); }
    void keep(std::unique_ptr<Pass> p) { last = std::move(p); }
    int both(std::unique_ptr<Pass> a, std::unique_ptr<Pass> b) { return a->run() - b->run(); }
    void with(int k, std::unique_ptr<Pass> p, int j) { sum += k * p->run() + j; }
};
template <class T> struct Box { T g; int fill() { g.add(std::unique_ptr<Pass>(new Two())); g.keep(std::unique_ptr<Pass>(new Pass(5))); return g.sum; } };
template <class T> int fill(T k) {
    Group g;
    g.add(std::unique_ptr<Pass>(new Two()));
    g.add(std::unique_ptr<Pass>(new Pass()));
    g.keep(std::unique_ptr<Pass>(new Pass(7)));
    g.keep(std::unique_ptr<Pass>(new Two()));
    g.sum += g.both(std::unique_ptr<Pass>(new Two()), std::unique_ptr<Pass>(new Pass(3)));
    g.with(static_cast<int>(k), std::unique_ptr<Pass>(new Pass(4)), 1);
    std::unique_ptr<Pass> named(new Pass(9));
    g.add(std::move(named));
    return g.sum + g.last->run() + (named.get() == 0) * 1000;
}
template <class G> int dep(G &g) { g.add(std::unique_ptr<Pass>(new Two())); g.keep(std::unique_ptr<Pass>(new Pass(6))); return g.sum + g.last->run(); }
int main() {
    int a = fill(4L);
    std::printf("%d g%d\n", a, gone);
    int b;
    { Group g; b = dep(g); Box<Group> bx; b += bx.fill() * 100; }
    std::printf("%d g%d\n", b, gone);
    return 0;
}
