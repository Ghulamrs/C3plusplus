#include <cstdio>
#include <string>
#include <vector>
#include <memory>
static int copies, moves, dtors;
struct Cnt {
    int v;
    Cnt(int x = 0) : v(x) {}
    Cnt(const Cnt &o) : v(o.v) { copies++; }
    Cnt(Cnt &&o) : v(o.v) { o.v = -1; moves++; }
    ~Cnt() { dtors++; }
};
struct CopyOnly { int v; CopyOnly(int x = 0) : v(x) {} CopyOnly(const CopyOnly &o) : v(o.v) { copies += 100; } };
struct Triv { int a[4]; };
template <class T> static T keep(T a) { return a; }
template <class T> static T keepRef(const T &a) { return a; }
template <class T> static T keepMut(T &a) { return a; }
template <class T> static T keepRv(T &&a) { return static_cast<T &&>(a); }
template <class T> static T pickp(T a, T b, bool f) { if (f) return a; return b; }
template <class T, class U> static U second(T a, U b) { (void)a; return b; }
template <class T> static T twice(T a) { return keep(keep(a)); }
template <class K> static Cnt fixed(K k, Cnt c) { c.v += (int)k; return c; }
int main() {
    Cnt c(5);
    { Cnt r = keep(c); std::printf("%d c%d m%d d%d\n", r.v, copies, moves, dtors); }
    { Cnt r = keepRef(c); std::printf("%d c%d m%d d%d\n", r.v, copies, moves, dtors); }
    { Cnt r = keepMut(c); std::printf("%d c%d m%d d%d\n", r.v, copies, moves, dtors); }
    { Cnt r = keepRv(Cnt(8)); std::printf("%d c%d m%d d%d\n", r.v, copies, moves, dtors); }
    { Cnt r = pickp(c, c, false); std::printf("%d c%d m%d d%d\n", r.v, copies, moves, dtors); }
    { Cnt r = second(1.5, c); std::printf("%d c%d m%d d%d\n", r.v, copies, moves, dtors); }
    { Cnt r = twice(c); std::printf("%d c%d m%d d%d\n", r.v, copies, moves, dtors); }
    { Cnt r = fixed('\2', c); std::printf("%d c%d m%d d%d\n", r.v, copies, moves, dtors); }
    CopyOnly co(3); int kv = keep(co).v; Triv t = { { 1, 2, 3, 4 } };
    std::vector<int> v(3, 7);
    std::string s("str");
    std::unique_ptr<int> p = keep(std::unique_ptr<int>(new int(11)));
    std::printf("%d c%d %d %d %s %d %g %d\n", kv, copies, keep(t).a[3], (int)keep(v).size(), keep(s).c_str(), *p, keep(2.5), (int)twice(v)[2]);
    return 0;
}
