#include <cstdio>
struct D1 { int v; };
struct E { int v; explicit E(const D1 &d) : v(d.v + 50) {} };
template <class T> struct Src { T base; D1 d1() const { D1 d = {(int)base}; return d; } };
template <class T> struct Use {
    Src<T> s;
    int expl() { return static_cast<E>(s.d1()).v; }
};
int main() {
    Use<int> u = {{1}};
    printf("%d\n", u.expl());
    return 0;
}
