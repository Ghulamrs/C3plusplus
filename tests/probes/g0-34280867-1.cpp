#include <cstdio>
#include <vector>
struct Span { int from; int to; };
struct P { int a; double b; };
struct Q { char c; short s; long long l; float f; bool b; const char *p; };
struct Arr { int a[2]; int z; };
struct Nest { Span s; int k; };
struct Part { int a; int b; int c; };
enum Col { red, green = 5 };
struct E { Col c; int n; };
template <class T> int pick(T t) { P p = P{t, 2.5}; return p.a + static_cast<int>(p.b * 2); }
template <class T> long long wide(T t) { Q q = Q{'a', static_cast<short>(3), 1LL << 33, 1.5f, true, "pq"}; Q r = Q{'b'}; (void)t; return q.c + q.s + (q.l >> 30) + (long long)q.f + q.b + q.p[1] + r.c + r.s + r.l + (r.p == 0); }
template <class T> int part(T t) { Part a = Part{t}; Part b = Part{t, t}; Part c = Part{}; return a.a + a.b + a.c + b.b * 10 + b.c + c.a + c.b; }
template <class T> int en(T t) { E e = E{green, t}; E f = E{Col(t), 2}; return e.c + e.n + f.c * 10; }
template <class T> int sum(Span s, T t) { return s.from * 100 + s.to + t; }
template <class T> int args(T t) { return sum(Span{t, 2}, t) + sum(Span{1, t}, 0) + Span{t, t + 1}.to; }
template <class T> Span ret(T t) { return Span{t, t * 2}; }
template <class T> int cond(T t) { Span s = t > 2 ? Span{t, 1} : Span{0, t}; return s.from * 10 + s.to; }
template <class T> int vec(T t) { std::vector<Span> v; v.push_back(Span{t, 2}); v.push_back(Span{3, t}); v.insert(v.begin(), Span{t, t}); v[1] = Span{9, t}; return v[0].from + v[1].from * 10 + v[2].to * 100 + (int)v.size() * 1000; }
template <class E2> struct Spans {
    int n;
    template <class F> void build(F f) { std::vector<Span> spans; spans.push_back(Span{f(1), 2}); Span t = Span{3, f(4)}; const Span &r = Span{f(5), f(6)}; n += spans[0].from + t.to + r.from + r.to; }
};
int main() {
    Spans<int> g; g.n = 0; g.build([](int x) { return x * 10; });
    printf("%d %d %d %lld %lld\n", g.n, pick(3), pick(7), wide(1), wide('x'));
    printf("%d %d %d %d %d %d\n", part(4), 0, en(1), args(3), ret(4).to, cond(1) + cond(5));
    printf("%d %d\n", vec(7), vec(1));
    return 0;
}
