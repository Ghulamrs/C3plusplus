#include <cstdio>
#include <utility>
int copies = 0, dtors = 0;
struct K { int v; };
struct T { int v; T(int x) : v(x) {} T(const T &o) : v(o.v) { copies++; } ~T() { dtors++; } };
struct Base { int b; }; struct Der : Base { int d; };
struct Bump { int operator()(K &k) const { return ++k.v; } };
struct Read { int operator()(const K &k, int n) const { return k.v * n; } };
struct Two { int operator()(K &a, const K &b) const { a.v += b.v; return a.v; } };
struct RefT { int operator()(const T &t) const { return t.v + 1; } };
struct MutT { int operator()(T &t) const { return t.v *= 2; } };
struct ByBase { int operator()(Base &b) const { return b.b += 3; } };
struct CBase { int operator()(const Base &b) const { return b.b + 30; } };
struct Stateful { int n; int operator()(K &k) { n++; return k.v + n; } };
struct RetRef { K &operator()(K &k) const { return k; } };
template <class F, class... A> int relay(const F &f, A &&...a) { return f(std::forward<A>(a)...); }
template <class F, class... A> int relayM(F &f, A &&...a) { return f(std::forward<A>(a)...); }
template <class F, class... A> void bump2(const F &f, A &&...a) { f(std::forward<A>(a)...).v += 1000; }
int main() {
    {
        K k = {4}; const K c = {5}; T t(6); const T ct(7); Der d; d.b = 1; d.d = 2; const Der cd = d;
        int r1 = relay(Bump(), k), r2 = relay(Read(), c, 2), r3 = relay(Read(), k, 3), r4 = relay(Two(), k, c), r5 = relay(Two(), k, k);
        int r6 = relay(RefT(), t), r7 = relay(RefT(), ct), r8 = relay(MutT(), t), r9 = relay(ByBase(), d), r10 = relay(CBase(), cd), r11 = relay(CBase(), d);
        Stateful s = {0}; int r12 = relayM(s, k) + relayM(s, k);
        bump2(RetRef(), k);
        printf("%d %d %d %d %d %d %d %d %d %d %d %d\n", r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11, r12);
        printf("%d %d %d %d %d\n", k.v, t.v, d.b, s.n, copies);
    }
    printf("%d\n", dtors);
    return 0;
}
