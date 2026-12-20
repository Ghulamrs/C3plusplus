#include <cstdio>
#include <utility>
#include <string>
static int copies, moves, dtors;
struct Fn {
    int k;
    Fn(int x) : k(x) {}
    Fn(const Fn &o) : k(o.k) { copies++; }
    Fn(Fn &&o) : k(o.k) { o.k = -1; moves++; }
    ~Fn() { dtors++; }
    int operator()() const { return k * 2; }
};
struct CopyOnly { int k; CopyOnly(int x) : k(x) {} CopyOnly(const CopyOnly &o) : k(o.k) { copies += 100; } int operator()() const { return k; } };
struct Triv { int k; int pad[3]; int operator()() const { return k + pad[2]; } };
struct Body { virtual ~Body() {} virtual int run() = 0; };
template <class F> struct Call : Body {
    F f;
    explicit Call(F &&g) : f(std::move(g)) {}
    Call(const F &g, int) : f(std::move(g)) {}
    Call(F g, char) : f(std::move(g)) {}
    Call(F &g, long) : f(std::move(g)) {}
    int run() { return f(); }
};
template <class F, class G> struct Two {
    F f; G g; std::string name;
    Two(F a, G b, std::string n) : f(std::move(a)), g(std::move(b)), name(std::move(n)) {}
    Two(std::pair<F, G> p, const char *n) : f(std::move(p.first)), g(std::move(p.second)), name(std::move(n)) {}
};
int main() {
    int r = 0;
    { Call<Fn> a(Fn(3)); r = a.run(); std::printf("%d c%d m%d d%d\n", r, copies, moves, dtors); }
    { Fn x(4); Call<Fn> a(x, 0); r = a.run() + x.k; std::printf("%d c%d m%d d%d\n", r, copies, moves, dtors); }
    { Fn x(5); Call<Fn> a(x, 'c'); r = a.run() + x.k; std::printf("%d c%d m%d d%d\n", r, copies, moves, dtors); }
    { Fn x(6); Call<Fn> a(x, 1L); r = a.run() + x.k; std::printf("%d c%d m%d d%d\n", r, copies, moves, dtors); }
    { CopyOnly c(7); Call<CopyOnly> a(c, 0); Call<CopyOnly> b(std::move(c)); std::printf("%d c%d\n", a.run() + b.run(), copies); }
    { Triv t = { 8, { 1, 2, 3 } }; Call<Triv> a(std::move(t)); Call<Triv> b(t, 'c'); std::printf("%d\n", a.run() + b.run()); }
    { Fn x(9); Triv t = { 1, { 0, 0, 5 } }; Two<Fn, Triv> w(x, t, std::string("nm")); std::printf("%d %s c%d m%d d%d\n", w.f() + w.g(), w.name.c_str(), copies, moves, dtors); }
    { Fn x(2); Two<Fn, int> w(std::pair<Fn, int>(x, 4), "pq"); std::printf("%d %d %s c%d m%d d%d\n", w.f(), w.g, w.name.c_str(), copies, moves, dtors); }
    int n = 3, k = 0;
    Body *b = new Call<Fn>(Fn(n));
    k = b->run();
    delete b;
    std::printf("%d d%d\n", k, dtors);
    return 0;
}
