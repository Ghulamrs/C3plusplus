#include <cstdio>
#include <utility>
int copies = 0, moves = 0;
struct Tr {
    int v;
    Tr(int x = 0) : v(x) {}
    Tr(const Tr &o) : v(o.v) { ++copies; }
    Tr(Tr &&o) : v(o.v) { ++moves; }
};
struct Unary { Tr l; Unary(Tr l) : l(l) {} };
template <class T, class A> T *make(A &&a) { return new T(std::forward<A>(a)); }
int main() {
    const Tr cl(3);
    Unary *u = make<Unary>(std::move(cl));
    std::printf("%d copies=%d moves=%d\n", u->l.v, copies, moves);
    delete u;
    return 0;
}
