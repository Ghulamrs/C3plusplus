#include <cstdio>
#include <utility>
#include <vector>
int copies = 0, moves = 0;
struct C { int v; C(int x = 0) : v(x) {} C(const C &o) : v(o.v) { copies++; } C(C &&o) : v(o.v) { moves++; o.v = -1; }
           C &operator=(const C &o) { v = o.v; copies += 10; return *this; } C &operator=(C &&o) { v = o.v; o.v = -2; moves += 10; return *this; } };
template <class T> struct Wrap {
    T *p;
    template <class I> int at(I i) const { auto x = p[i]; const auto y = *p; auto &r = p[i]; auto *q = p; auto z = *q; (void)r; return (int)x + (int)y + (int)z; }
    void rot() { auto first = *p; *p = p[1]; p[1] = first; }
};
template <class It> void swapAt(It a, It b) { auto held = std::move(*a); *a = std::move(*b); *b = std::move(held); }
template <class V> int viaVector(V &v) { auto x = v[0]; auto it = v.begin(); auto y = *it; auto z = *(it + 1); return (int)(x + y + z); }
template <class It> int doublePtr(It pp) { auto p = *pp; auto x = *p; auto y = (*pp)[1]; auto z = **pp; return x + y + z; }
int main() {
    int a[3] = {4, 5, 6}; double d[3] = {1.5, 2.5, 3.5}; unsigned short us[2] = {65535, 1};
    Wrap<int> wi = {a}; Wrap<double> wd = {d}; Wrap<unsigned short> wu = {us};
    printf("%d %d %d\n", wi.at(1), wd.at(2L), wu.at((char)1));
    wi.rot(); wd.rot(); wu.rot();
    printf("%d %g %d\n", a[0], d[0], us[0]);
    C cs[2] = {C(1), C(2)};
    swapAt(cs, cs + 1);
    printf("%d %d %d %d\n", cs[0].v, cs[1].v, copies, moves);
    std::vector<int> v; v.push_back(3); v.push_back(4);
    std::vector<char> vc(2, 'a');
    int *ap = a;
    printf("%d %d %d\n", viaVector(v), viaVector(vc), doublePtr(&ap));
    return 0;
}
