#include <cstdio>
#include <map>
#include <vector>
enum Color { Red = 2, Blue = 7 };
struct EInt { int v; };
struct EChar { char v; };
struct EWide { long long v; };
struct EDbl { double v; };
struct EEnum { Color v; };
struct EBool { bool v; };
template <class E> struct Flow {
    long long total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f) {
        std::map<int, int> at;
        std::map<long long, int> wide;
        std::map<double, int> dbl;
        std::vector<int> vec(300);
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            at[e.v] = k + 1;
            at[e.v] += 10;
            wide[e.v] = k + 2;
            dbl[e.v] = k + 3;
            vec[e.v] = k + 4;
            vec[e.v]++;
        }
        for (std::map<int, int>::iterator it = at.begin(); it != at.end(); ++it) total = total * 7 + it->first * 100 + it->second;
        for (std::map<long long, int>::iterator it = wide.begin(); it != wide.end(); ++it) total = total * 7 + it->first * 100 + it->second;
        for (std::map<double, int>::iterator it = dbl.begin(); it != dbl.end(); ++it) total = total * 7 + static_cast<long long>(it->first * 4) + it->second;
        for (int q = 0; q < 300; ++q) total += vec[q] * q;
        total += f(1);
    }
};
struct One { int operator()(int x) const { return x; } };
template <class E, class A, class B, class C> static void go(A a, B b, C c) {
    std::vector<E> v(3);
    v[0].v = a; v[1].v = b; v[2].v = c;
    Flow<E> fl;
    fl.build(v, One());
    std::printf("%lld\n", fl.total);
}
int main() {
    go<EInt>(1, 2, 1);
    go<EChar>('a', 'b', 'a');
    go<EWide>(5LL, 250LL, 5LL);
    go<EDbl>(1.5, 2.75, 1.25);
    go<EEnum>(Red, Blue, Red);
    go<EBool>(true, false, true);
    return 0;
}
