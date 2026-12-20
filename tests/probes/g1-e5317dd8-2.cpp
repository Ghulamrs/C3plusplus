#include <cstdio>
#include <vector>
int byInt = 0, byDbl = 0, byStr = 0, byConst = 0;
struct Table {
    int cells[16];
    Table() { for (int i = 0; i < 16; ++i) cells[i] = 0; }
    int &operator[](int k) { ++byInt; return cells[k & 15]; }
    int &operator[](double k) { ++byDbl; return cells[static_cast<int>(k * 2) & 15]; }
    int &operator[](const char *k) { ++byStr; return cells[k[0] & 15]; }
    const int &operator[](int k) const { ++byConst; return cells[k & 15]; }
};
struct EInt { int v; };
struct EDbl { double v; };
struct EStr { const char *v; };
struct EShort { short v; };
struct EFloat { float v; };
template <class E> struct Flow {
    long long total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f) {
        Table at;
        const Table &ct = at;
        Table *pt = &at;
        Table both[2];
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            at[e.v] = k + 1;
            at[e.v] += f(k);
            at[s[k].v] *= 2;
            both[1][e.v] = 3;
            total += at[e.v] + both[1][e.v];
        }
        for (int q = 0; q < 16; ++q) total = total * 3 + ct[q];
    }
};
struct One { int operator()(int x) const { return x + 1; } };
template <class E, class A> static void go(A a, A b) {
    std::vector<E> v(2);
    v[0].v = a; v[1].v = b;
    Flow<E> fl;
    fl.build(v, One());
    std::printf("%lld int=%d dbl=%d str=%d const=%d\n", fl.total, byInt, byDbl, byStr, byConst);
}
int main() {
    go<EInt, int>(1, 2);
    go<EDbl, double>(1.5, 2.5);
    go<EStr, const char *>("a", "c");
    go<EShort, short>(3, 4);
    go<EFloat, float>(0.5f, 3.5f);
    return 0;
}
