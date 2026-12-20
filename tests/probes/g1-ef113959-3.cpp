#include <cstdio>
#include <string>
#include <utility>
#include <vector>
int moves = 0, copies = 0;
struct Tok { std::string s; Tok(const char *c) : s(c) {} Tok(const Tok &o) : s(o.s) { ++copies; } Tok(Tok &&o) : s(std::move(o.s)) { ++moves; } };
struct Explicit { int v; Explicit(int x) : v(x) {} Explicit(Explicit &&o) : v(o.v + 100) {} Explicit(const Explicit &o) : v(o.v + 1) {} };
struct Node {
    std::string name; std::vector<int> kids; Tok tok;
    Node(std::string name, std::vector<int> kids, Tok tok) : name(std::move(name)), kids(std::move(kids)), tok(std::move(tok)) {}
};
struct Derived : Node { int extra; Derived(std::string n, Tok t, int e) : Node(std::move(n), std::vector<int>(e, 1), std::move(t)), extra(e) {} };
struct Holder { Explicit e; Holder(Explicit e) : e(e) {} };
template <class T, class... A> T *make(A &&...args) { return new T(std::forward<A>(args)...); }
template <class T, class A, class B, class C> T *make3(A a, B b, C c) { return new T(std::move(a), std::move(b), std::move(c)); }
int main() {
    std::string n = "abc";
    std::vector<int> k(3, 2);
    Tok t("tok");
    Node *a = make<Node>(std::move(n), std::move(k), std::move(t));
    std::printf("%s %d %s m=%d c=%d\n", a->name.c_str(), static_cast<int>(a->kids.size()), a->tok.s.c_str(), moves, copies);
    std::string n2 = "xy"; std::vector<int> k2(4, 1); Tok t2("q");
    Node *b = make3<Node>(std::move(n2), std::move(k2), std::move(t2));
    std::printf("%s %d %s m=%d c=%d\n", b->name.c_str(), static_cast<int>(b->kids.size()), b->tok.s.c_str(), moves, copies);
    Derived *d = make<Derived>(std::string("dd"), Tok("z"), 5);
    Explicit e(1);
    Holder *h = make<Holder>(std::move(e));
    std::printf("%s %d %d %d m=%d c=%d\n", d->name.c_str(), static_cast<int>(d->kids.size()), d->extra, h->e.v, moves, copies);
    delete a; delete b; delete d; delete h;
    return 0;
}
