#include <cstdio>
struct Lit { double d; const char *a; Lit(double x = 0.5, const char *p = "left") : d(x), a(p) {} };
template <class T> struct Opt {
    bool has; T v;
    Opt() : has(false), v(T()) {}
};
int main() {
    Opt<Lit> l;
    printf("%g %s\n", l.v.d, l.v.a);
    return 0;
}
