#include <cstdio>
struct M { int v; M(int x) : v(x) {} M(const M &o) : v(o.v + 1) {} M(M &&o) : v(o.v + 100) {} };
int mo(M m) { return m.v; }
template <class R, class... A> struct Held {
    R (*call_)(A...);
    R operator()(A... a) const { return call_(a...); }
};
int main() {
    Held<int, M> h = {mo};
    M m(1);
    printf("%d\n", h(m));
    return 0;
}
