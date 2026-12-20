#include <cstdio>
#include <string>
struct Val { int n; std::string s; Val(int x = 9, const std::string &t = "dflt") : n(x), s(t) {} };
struct Lit { double d; const char *a; Lit(double x = 0.5, const char *p = "left") : d(x), a(p) {} };
template <class T> struct Opt {
    T *alloc() const { return new T(); }
};
int main() {
    Opt<Val> o; Opt<Lit> l;
    Val *p = o.alloc(); Lit *q = l.alloc();
    printf("%d %s %g %s\n", p->n, p->s.c_str(), q->d, q->a);
    delete p; delete q;
    return 0;
}
