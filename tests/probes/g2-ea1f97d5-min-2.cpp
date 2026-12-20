#include <cstdio>
struct Raw { int n; };
struct M { int bias; template <class R> M(const R &r, int extra); };
template <class R> M::M(const R &r, int extra) : bias(r.n + extra) {}
int main() { Raw r; r.n = 2; M m(r, 4); std::printf("%d\n", m.bias); return 0; }
