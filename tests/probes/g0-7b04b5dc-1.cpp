#include <cstdio>
#include <functional>
#include <string>
static int live = 0, copies = 0, moves = 0;
struct Tracked { int v; explicit Tracked(int x) : v(x) { live++; } Tracked(const Tracked &o) : v(o.v) { live++; copies++; } ~Tracked() { live--; v = -77; } };
struct MoveOnlyish { int v; MoveOnlyish(int x) : v(x) {} MoveOnlyish(const MoveOnlyish &o) : v(o.v + 1) {} MoveOnlyish(MoveOnlyish &&o) : v(o.v + 100) { moves++; } };
struct Virt { int v; Virt(int x) : v(x) {} virtual ~Virt() {} virtual int get() const { return v; } };
struct Small { char c; ~Small() { live += 0; } };
struct Triv { long a, b, c; };
int size(std::string t) { return (int)t.size(); }
int both(std::string s, const std::string &t) { return (int)(s.size() + t.size()); }
int value(Tracked t) { return t.v; }
int mix(int a, Tracked t, double d, std::string s, Tracked u, Triv tr, Small sm, long long z) { return a + t.v + (int)d + (int)s.size() + u.v + (int)tr.c + sm.c + (int)z; }
int mo(MoveOnlyish m) { return m.v; }
int virt(Virt v, const Virt &r) { return v.get() + r.get(); }
std::string cat(std::string a, std::string b) { return a + b; }
Tracked pass(Tracked t) { t.v++; return t; }
template <class R, class... A> struct Held {
    R (*call_)(A...);
    R operator()(A... a) const { return call_(a...); }
    R twice(A... a) const { call_(a...); return call_(a...); }
};
template <class... A> int count(A... a) { return (int)sizeof...(a); }
template <class... A> int first(int n, A... a) { return n + count(a...); }
template <class T, class... A> int head(T t, A... rest) { return t.v + (int)sizeof...(rest); }
int main() {
    std::string s("abc");
    {
        Tracked t(9); Triv tr = {1, 2, 3}; Small sm = {'a'}; Virt v(5);
        Held<int, std::string> h = {size}; Held<int, std::string, const std::string &> h2 = {both}; Held<int, Tracked> h3 = {value};
        Held<int, int, Tracked, double, std::string, Tracked, Triv, Small, long long> h4 = {mix}; Held<int, MoveOnlyish> h5 = {mo}; Held<int, Virt, const Virt &> h6 = {virt};
        Held<std::string, std::string, std::string> h7 = {cat}; Held<Tracked, Tracked> h8 = {pass};
        int a1 = h(s), a2 = h2(s, s), a3 = h3(t), a4 = h4(1, t, 2.5, s, Tracked(4), tr, sm, 7LL), a5 = h5(MoveOnlyish(1)), a6 = h6(v, v), a7 = h3.twice(t), a8 = h8(t).v;
        printf("%d %d %d %d %d %d %d %d %s %d\n", a1, a2, a3, a4, a5, a6, a7, a8, h7(s, "de").c_str(), live);
        std::function<int(std::string)> f = size; std::function<int(Tracked)> g = value; std::function<int(int, Tracked, double, std::string, Tracked, Triv, Small, long long)> m = mix;
        int b1 = f(s), b2 = g(t), b3 = m(1, t, 2.5, s, t, tr, sm, 7LL), b4 = count(s, t, s), b5 = first(10, t, s, tr), b6 = head(t, s, v, sm), b7 = count();
        printf("%d %d %d %d %d %d %d %d %d\n", b1, b2, b3, b4, b5, b6, b7, t.v, live);
    }
    printf("%d\n", live);
    return 0;
}
