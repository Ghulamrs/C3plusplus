#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>
int conv = 0, cp = 0, mv = 0, gone = 0;
struct Name { std::string s; Name(const char *c) : s(c) { conv++; } Name(const std::string &c) : s(c + "!") { conv++; } Name(const Name &o) : s(o.s + "c") { cp++; } Name(Name &&o) : s(o.s + "m") { mv++; } ~Name() { gone++; } };
struct Num { long long v; Num(int x) : v(x) { conv++; } Num(double x) : v((long long)(x * 100)) { conv += 10; } };
template <class T, class... A> std::unique_ptr<T> make_owned(A &&... args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }
struct ByVal { ByVal(Name n, Num k) : s(n.s), v(k.v) {} std::string s; long long v; };
struct ByRef { ByRef(const Name &n, const Num &k, const std::string &t) : s(n.s + t), v(k.v) {} std::string s; long long v; };
struct ByMove { ByMove(Name &&n, std::string &&t, std::unique_ptr<int> p) : s(n.s + t), v(p ? *p : -1) {} std::string s; int v; };
struct Many { Many(std::string a, std::string b, std::vector<int> v, std::shared_ptr<int> p, const char *raw, double d = 1.5) : s(a + b + raw), n((int)v.size() + (p ? *p : 0)), d_(d) {} std::string s; int n; double d_; };
struct Chain { Chain(Name n) : s(n.s) {} std::string s; };
int main() {
    std::string ls("L"); const std::string cs("C"); Name nm("N");
    std::unique_ptr<ByVal> a = make_owned<ByVal>("lit", 3), b = make_owned<ByVal>(ls, 2.5), c = make_owned<ByVal>(nm, 'x'), d = make_owned<ByVal>(std::move(nm), 7L);
    std::unique_ptr<ByRef> e = make_owned<ByRef>("ref", 4, "t"), f = make_owned<ByRef>(cs, 1.25f, cs), g = make_owned<ByRef>(std::string("tmp"), (short)9, ls);
    std::unique_ptr<ByMove> h = make_owned<ByMove>("mv", "s", nullptr), i = make_owned<ByMove>(ls, std::string("x"), std::unique_ptr<int>(new int(5)));
    std::unique_ptr<Many> j = make_owned<Many>("a", ls, std::vector<int>(3, 1), nullptr, "raw"), k = make_owned<Many>(cs, "b", std::vector<int>(), std::make_shared<int>(8), "w", 2);
    std::unique_ptr<Chain> l = make_owned<Chain>("chain"), m = make_owned<Chain>(cs);
    std::printf("%s %lld|%s %lld|%s %lld|%s %lld|%s %lld|%s %lld|%s %lld|%s %d|%s %d|%s %d %g|%s %d %g|%s %s\n", a->s.c_str(), a->v, b->s.c_str(), b->v, c->s.c_str(), c->v, d->s.c_str(), d->v, e->s.c_str(), e->v, f->s.c_str(), f->v, g->s.c_str(), g->v,
        h->s.c_str(), h->v, i->s.c_str(), i->v, j->s.c_str(), j->n, j->d_, k->s.c_str(), k->n, k->d_, l->s.c_str(), m->s.c_str());
    std::printf("%d %d\n", conv, cp + mv - gone);
    return 0;
}
