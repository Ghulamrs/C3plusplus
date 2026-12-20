#include <cstdio>
struct Cnt {
    int v;
    Cnt(int x = 0) : v(x) {}
    Cnt(const Cnt &o) : v(o.v) {}
};
struct Sz { int size() const { return 3; } };
template <class A> static Cnt local(const A &a) { Cnt t; t.v = a.size(); return t; }
int main() {
    Sz a;
    std::printf("%d\n", local(a).v);
    return 0;
}
