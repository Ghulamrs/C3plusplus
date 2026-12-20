#include <cstdio>
#include <algorithm>
#include <vector>
static int copies, dtors;
struct Ver {
    int major, minor;
    Ver(int a, int b) : major(a), minor(b) {}
    Ver(const Ver &o) : major(o.major), minor(o.minor) { copies++; }
    ~Ver() { dtors++; }
    bool operator<(const Ver &o) const { return major < o.major || (major == o.major && minor < o.minor); }
};
template <class T> const T &least(const T &a, const T &b) { if (b < a) return b; return a; }
template <class T> T &most(T &a, T &b) { if (a < b) return b; return a; }
template <class T> T &same(T &a) { return a; }
template <class T> const T &csame(const T &a) { return a; }
template <class T> T &&fwd(T &a) { return static_cast<T &&>(a); }
template <class C> typename C::value_type &at0(C &c) { return c[0]; }
template <class T> T *&pslot(T *&p) { return p; }
template <class T> T &deref(T *p) { return *p; }
template <class T> T copyOut(const T &a) { return least(a, a); }
int main() {
    Ver a(1, 5), b(1, 3), c(2, 0);
    const Ver &lo = least(a, b);
    Ver &hi = most(a, c);
    Ver &s = same(b);
    const Ver &cs = csame(c);
    Ver &&f = fwd(a);
    std::vector<Ver> v(2, a);
    copies = 0;
    at0(v).minor = 8;
    Ver *p = &a;
    pslot(p) = &b;
    deref(p).minor = 4;
    const Ver &mn = std::min(a, b);
    const Ver &mx = std::max(a, c);
    int i = 3, j = 4;
    same(i) = 9; most(i, j) = 0;
    std::printf("%d %d %d %d %d %d %d %d %d %d %d %d %d c%d\n", &lo == &b, &hi == &c, &s == &b, &cs == &c, &f == &a, v[0].minor, b.minor, &mn == &b, &mx == &c, i, j,
                std::min(i, j), least(2.5, 1.5) < 2, copies);
    { Ver o = copyOut(c); std::printf("%d c%d\n", o.major, copies); }
    return 0;
}
