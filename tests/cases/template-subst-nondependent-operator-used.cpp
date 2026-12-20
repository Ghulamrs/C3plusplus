#include <cstdio>
#include <string>
struct Count {
    int n;
    Count &operator+=(int k) { n += k; return *this; }
    Count operator-() const { Count c; c.n = -n; return c; }
};
template <class T> struct S {
    T v;
    const char *name() const { return "alpha"; }
    std::string both() const { return std::string("x:") + name(); }
    int bump() const { Count c; c.n = 4; c += 3; return (-c).n; }
};
int main() {
    S<int> a;
    a.v = 0;
    std::printf("%s %d\n", a.both().c_str(), a.bump());
}
