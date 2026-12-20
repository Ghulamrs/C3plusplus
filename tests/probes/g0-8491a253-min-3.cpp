#include <cstdio>
struct D1 { int v; };
struct C { int v; C(const D1 &d) : v(d.v + 10) {} };
template <class T> struct Src { T base; D1 d1() const { D1 d = {1}; return d; } };
template <class T> struct Use {
    Src<T> s;
    C ret() { return s.d1(); }
};
int main() {
    Use<int> u = {{1}};
    printf("%d\n", u.ret().v);
    return 0;
}
