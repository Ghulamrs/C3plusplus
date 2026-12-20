#include <cstdio>
struct Pair { int x; int y; };
struct S {
    template <class P> int h(P *p) const { return 1; }
    template <class P> int h(P p) const { return 2; }
};
int main() {
    S s;
    Pair p;
    std::printf("%d %d\n", s.h(&p), s.h<Pair *>(&p));
    return 0;
}
