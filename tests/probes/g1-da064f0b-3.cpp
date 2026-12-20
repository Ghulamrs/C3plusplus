#include <cstdio>
#include <vector>
namespace q {
struct Small { char c; };
struct Mid { int a, b, c; };
struct Big { double d[6]; long long tag; };
struct Aligned { char c; long double ld; };
struct WithRef { const int &r; int v; };
template <class E> double sizes(const std::vector<E> &s) {
    double n = 0;
    for (std::size_t k = 0; k < s.size(); ++k) {
        const Small a = smallOf(s[k].ins);
        const Mid b = midOf(s[k].ins);
        const Big c = bigOf(s[k].ins);
        const Aligned d = alignedOf(s[k].ins);
        const WithRef e = refOf(s[k].ins);
        n += a.c + b.a + b.b * 2 + b.c * 3 + c.d[5] + c.tag + static_cast<double>(d.ld) + d.c + e.r + e.v;
    }
    return n;
}
template <class E, class T> T typed(const std::vector<E> &s, T seed) {
    for (std::size_t k = 0; k < s.size(); ++k) {
        const Mid b = midOf(s[k].ins);
        const Big c = bigOf(s[k].ins);
        seed += static_cast<T>(b.c + c.d[2]);
    }
    return seed;
}
struct Ins { int op = 0; };
struct Entry { Ins ins; };
Small smallOf(const Ins &i) { Small s = { static_cast<char>(i.op + 1) }; return s; }
Mid midOf(const Ins &i) { Mid m = { i.op, i.op + 1, i.op + 2 }; return m; }
Big bigOf(const Ins &i) { Big b = { { 1, 2, 3.5, 4, 5, i.op + 0.25 }, i.op * 100LL }; return b; }
Aligned alignedOf(const Ins &i) { Aligned a; a.c = 2; a.ld = i.op * 1.5L; return a; }
WithRef refOf(const Ins &i) { WithRef w = { i.op, i.op * 5 }; return w; }
}
int main() {
    std::vector<q::Entry> v(4);
    v[0].ins.op = 2; v[1].ins.op = 1; v[3].ins.op = 7;
    std::printf("%.2f %d %lld %.2f %d\n", q::sizes(v), q::typed(v, 1), q::typed(v, 5LL), q::typed(v, 0.5), q::typed(v, 'a'));
    return 0;
}
