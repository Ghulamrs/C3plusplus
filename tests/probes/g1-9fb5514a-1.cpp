#include <cstdio>
int copies = 0, dtors = 0;
struct Id { unsigned v; };
struct Wide { long long a, b, c, d; };
struct Dbl { double x, y; };
struct Counted { int v; Counted(int x = 0) : v(x) {} Counted(const Counted &o) : v(o.v) { ++copies; } ~Counted() { ++dtors; } };
struct Walker {
    int weights[3];
    template <class Visit> void each(Visit visit) const {
        for (unsigned k = 0; k < 3; k++) { Id id = { k }; visit(id, weights[k]); visit(id, static_cast<int>(id.v)); }
    }
    template <class Visit> long long wide(Visit visit) const {
        long long t = 0;
        for (unsigned k = 0; k < 3; k++) { Wide w = { 1, 2, 3, k }; const Dbl d = { 0.5, k * 2.0 }; t += visit(w, d, weights[k]); t += w.a * 1000; }
        return t;
    }
    template <class Visit> int counted(Visit visit) const {
        int t = 0;
        for (unsigned k = 0; k < 3; k++) { Counted c(k); t += visit(c); t += c.v * 100; }
        return t;
    }
    template <class Visit> int twoIds(Visit visit) const {
        int t = 0;
        for (unsigned k = 0; k < 3; k++) { Id a = { k }; const Id b = { k * 2 }; t += visit(a, b); t += visit(b, a) * 10; }
        return t;
    }
};
struct ByVal { int operator()(Id a, Id b) { a.v += 7; return static_cast<int>(a.v - b.v); } };
int main() {
    Walker w = { { 2, 3, 5 } };
    int total = 0;
    w.each([&](Id id, int weight) { id.v += 10; total += static_cast<int>(id.v) * weight; });
    w.each([&](Id, int weight) { total += weight; });
    long long a = w.wide([](Wide x, Dbl d, int wt) { x.a += 50; return x.a + x.b + x.c + x.d + static_cast<long long>(d.x * 4 + d.y) + wt; });
    int b = w.counted([](Counted c) { c.v += 3; return c.v; });
    int c = w.twoIds(ByVal());
    int d = w.twoIds([](Id x, const Id &y) { return static_cast<int>(x.v + y.v); });
    std::printf("%d %lld %d %d %d copies=%d dtors=%d\n", total, a, b, c, d, copies, dtors);
    return 0;
}
