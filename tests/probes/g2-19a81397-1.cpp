#include <cstdio>
#include <memory>
struct Group { int n; Group(int k) : n(k) {} virtual ~Group() {} int twice() const { return n * 2; } };
struct Six : Group { Six() : Group(6) {} };
struct Arg : Group { Arg(int a) : Group(a) {} };
struct Chain { std::unique_ptr<Group> *up; std::unique_ptr<Group> &operator->() const { return *up; } };
template <class T> int ident(T t) { return (int)t; }
template <class T> T *mk(T *p) { return p; }
template <class G> int own() {
    std::unique_ptr<Group> g(new G());
    return g->n;
}
template <class G, class A> int after(A a) {
    std::unique_ptr<Group> g(new G(a));
    int x = ident(a);
    int y = g->n;
    int z = ident(a + 1) + g->twice();
    std::unique_ptr<Group> h(mk(new G(a + 2)));
    Chain c = { &h };
    return x + y * 10 + z * 100 + h->n * 10000 + c->n * 100000 + ident(g->n) * 1000000;
}
template <class A> int nondep(A a, const std::unique_ptr<Group> &g) {
    int s = ident(a);
    s += g->n;
    s += ident(a) > 0 ? g->twice() : g->n;
    return s + (ident(a), g->n);
}
int main() {
    std::unique_ptr<Group> g(new Six());
    std::printf("%d %d %d %d\n", own<Six>(), after<Arg, int>(3), after<Arg, char>('\1'), nondep(2L, g));
    return 0;
}
