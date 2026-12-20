#include <cstdio>
#include <memory>
#include <string>
#include <vector>
static int made, gone;
struct Group { int n; Group(int k) : n(k) { made++; } virtual ~Group() { gone++; } virtual int kind() const { return 0; } };
struct Five : Group { Five() : Group(5) {} int kind() const { return 5; } };
struct Arg : Group { Arg(int a, int b) : Group(a * b) {} int kind() const { return 9; } };
template <class T> struct Hold {
    T *p;
    explicit Hold(T *q) : p(q) {}
    Hold(const Hold &o) : p(o.p) {}
    T *operator->() const { return p; }
};
template <class G> int own() { std::unique_ptr<Group> g(new G()); return g.get()->n + g->kind() * 10; }
template <class G, class A> int ownArgs(A a) { std::unique_ptr<Group> g(new G(a, 2)); std::unique_ptr<Group> h(std::move(g)); return h->n + (g.get() == 0) * 100; }
template <class G> int held() { Hold<Group> h(new G()); Hold<Group> c(h); int r = c->n + h->kind(); delete h.p; return r; }
template <class N> int sized(N n) { std::vector<int> v(n); std::vector<int> w(v); std::string s("abc"); std::string t(s); std::vector<N> u(n); return (int)(v.size() + w.size() * 10 + t.size() * 100 + u.size() * 1000); }
template <class P> int text(P p) { std::string s(p); std::string u(s); return (int)s.size() + (int)u.size(); }
template <class G> int pointer() { Group *raw(new G()); std::unique_ptr<Group> g(raw); std::unique_ptr<G> d(new G()); return g->n + d->kind(); }
int main() {
    int a = own<Five>();
    int b = ownArgs<Arg, int>(4);
    int c = held<Five>();
    int d = pointer<Five>();
    std::printf("%d %d %d %d %d %d %d m%d g%d\n", a, b, c, d, sized(3), sized((unsigned char)2), text("hello"), made, gone);
    return 0;
}
