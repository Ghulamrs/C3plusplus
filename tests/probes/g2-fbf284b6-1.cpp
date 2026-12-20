#include <cstdio>
#include <algorithm>
#include <string>
static int copies, lt;
struct Ver {
    int major, minor;
    Ver(int a, int b) : major(a), minor(b) {}
    Ver(const Ver &o) : major(o.major), minor(o.minor) { copies++; }
    bool operator<(const Ver &o) const { lt++; return major < o.major || (major == o.major && minor < o.minor); }
};
struct ByMinor { bool operator()(const Ver &a, const Ver &b) const { return a.minor < b.minor; } };
template <class T> T &pick(T &a, T &b, bool first) { return first ? a : b; }
template <class T> const T &cpick(const T &a, const T &b) { return b < a ? b : a; }
template <class T> T &&fwd(T &&t) { return static_cast<T &&>(t); }
template <class T> T *&slot(T *&p) { return p; }
template <class T> int &field(T &t) { return t.minor; }
int main() {
    Ver a(1, 5), b(1, 3), c(2, 0);
    const Ver &lo = std::min(a, b);
    const Ver &hi = std::max(std::max(a, b), c);
    const Ver &lom = c;
    std::printf("%d.%d %d.%d %d.%d %d %d %d c%d lt%d\n", lo.major, lo.minor, hi.major, hi.minor, lom.major, lom.minor,
                &lo == &b, &hi == &c, &lom == &c, copies, lt);
    pick(a, b, false).minor = 9;
    field(pick(a, c, true)) += 1;
    Ver *p = &a;
    slot(p) = &c;
    Ver &r = fwd(b);
    Ver v = fwd(Ver(7, 7));
    std::string s1("pear"), s2("apple");
    const std::string &sm = std::min(s1, s2);
    std::printf("%d %d %d %d %d %d %s %d c%d\n", a.minor, b.minor, p == &c, &r == &b, v.major, &cpick(a, b) == &a, sm.c_str(), std::max(3, 4), copies);
    return 0;
}
