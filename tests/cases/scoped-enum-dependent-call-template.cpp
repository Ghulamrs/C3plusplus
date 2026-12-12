#include <stdio.h>
enum class st { a, b };
template <class T> struct W { T v; T get() const { return v; } };
static st sign(long long n) { return n > 0 ? st::a : st::b; }
struct C {
    st now(long long n) { return sign(n); }
    template <class R> st later(const W<R> &w) { return now(w.get()); }
    template <class R> st free(const W<R> &w) { st s = sign(w.get()); return s; }
};
int main() {
    C c;
    W<int> up = { 3 }, down = { -2 };
    printf("%d %d %d\n", c.later(up) == st::a, c.later(down) == st::b, c.free(down) == st::a);
}
