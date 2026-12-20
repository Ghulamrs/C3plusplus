#include <cstdio>
static int w;
struct Group {
    int n;
    Group(int k) : n(k) { w = w * 10 + 1; }
    Group(double d) : n((int)(d * 10)) { w = w * 10 + 2; }
    Group(const char *p) : n(p[0]) { w = w * 10 + 3; }
};
struct Pass { virtual ~Pass() {} int run() const { return 7; } };
static Group *held;
template <class T> int build(T k) { held = new Group(k); int r = held->n; delete held; return r; }
template <class T> int both(T k) { Pass *p = new Pass(); held = new Group(static_cast<int>(k)); int r = p->run() + held->n; delete p; delete held; return r; }
int main() {
    int a = build(3), b = build(1.5), c = build("A"), d = build('c'), e = both(3L), f = both(2.9);
    std::printf("%d %d %d %d %d %d w%d\n", a, b, c, d, e, f, w);
    return 0;
}
