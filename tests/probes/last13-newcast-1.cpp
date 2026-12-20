#include <cstdio>
#include <type_traits>
#include <utility>
static int copy, move_, dtor;
struct Body { virtual ~Body() {} virtual int run() = 0; };
template <class F> struct Call : Body { F f; explicit Call(F &&g) : f(std::move(g)) {} int run() { return f(); } };
struct Task {
    Body *b;
    template <class F> explicit Task(F &&f) : b(0) { typedef typename std::decay<F>::type Fn; b = new Call<Fn>(Fn(std::forward<F>(f))); }
    ~Task() { delete b; }
};
struct Seven { int k; int operator()() { return k; } };
struct Heavy {
    int k;
    Heavy(int x) : k(x) {}
    Heavy(const Heavy &o) : k(o.k + 100) { copy++; }
    Heavy(Heavy &&o) : k(o.k + 1) { move_++; }
    ~Heavy() { dtor++; }
    int operator()() { return k; }
};
int main() {
    {
        Seven s = { 7 }; Task a(s);
        Heavy h(1); Task c(h); Task d(Heavy(5)); const Heavy ch(9); Task e(ch);
        std::printf("%d %d %d %d\n", a.b->run(), c.b->run(), d.b->run(), e.b->run());
    }
    std::printf("cp%d mv%d d%d\n", copy, move_, dtor);
    return 0;
}
