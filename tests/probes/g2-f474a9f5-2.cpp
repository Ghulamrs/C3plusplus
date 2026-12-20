#include <cstdio>
#include <algorithm>
#include <vector>
#include <string>
struct It {
    int *p;
    int &operator*() const { return *p; }
    It &operator++() { ++p; return *this; }
    It operator++(int) { It t = *this; ++p; return t; }
    It &operator--() { --p; return *this; }
    bool operator!=(const It &o) const { return p != o.p; }
    bool operator==(const It &o) const { return p == o.p; }
};
template <class I> void put(I at, I from) { *++at = *from; *at++ = *from; }
template <class I> int rd(I at) { int a = *++at; int b = *at++; int c = *--at; return a * 100 + b * 10 + c; }
template <class P> int deep(P pp) { int a = **++pp; int b = *++*pp; int c = **pp++; return a * 100 + b * 10 + c + **pp; }
template <class I, class O> O copyUp(I first, I last, O out) { while (first != last) *out++ = *first++; return out; }
template <class I> I uniq(I first, I last) { if (first == last) return last; I kept = first; while (++first != last) if (!(*kept == *first)) *++kept = *first; return ++kept; }
int main() {
    int a[] = { 0, 0, 0, 9 };
    It at = { a }, from = { a + 3 };
    put(at, from);
    int b[] = { 4, 5, 6, 7 };
    It bt = { b };
    int x[] = { 1, 2 }, y[] = { 3, 4 }, z[] = { 5, 6 };
    int *pp[] = { x, y, z };
    std::vector<int> v(4), w(4);
    for (int i = 0; i < 4; i++) v[i] = i / 2;
    std::vector<int>::iterator e = uniq(v.begin(), v.end());
    copyUp(b, b + 4, w.begin());
    std::string s[] = { "a", "a", "b", "c", "c" };
    std::string *se = uniq(s, s + 5);
    std::string *se2 = std::unique(s, se);
    double d[] = { 1.5, 1.5, 2.5 }; int u1 = (int)(uniq(d, d + 3) - d); int u2 = (int)(std::unique(d, d + 2) - d);
    std::printf("%d %d %d | %d %d %d | %d %d %d %s %d %d\n", a[1], a[2], rd(bt), rd(b), deep(pp), (int)(e - v.begin()), w[3], (int)(se - s), (int)(se2 - s), s[2].c_str(), u1, u2);
    return 0;
}
