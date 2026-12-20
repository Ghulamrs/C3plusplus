#include <cstdio>
#include <vector>
struct Cnt {
    int v;
    Cnt(int x = 0) : v(x) {}
    Cnt(const Cnt &o) : v(o.v) {}
};
template <class A> static Cnt local(const A &a) { Cnt t; t.v = (int)a.size(); return t; }
int main() {
    std::vector<char> a(3);
    std::printf("%d\n", local(a).v);
    return 0;
}
