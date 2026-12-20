#include <cstdio>
struct Raw { int n; };
struct Fat { int n; int pad[3]; };
struct Outer {
    struct Inner {
        int k;
        template <class R> int f(const R &r) const;
        template <class R> static int g(const R &r, int z);
    };
    template <class R> int h(const R &r) const;
    template <class T> int sz(const T &t) const;
    Inner in;
};
template <class R> int Outer::Inner::f(const R &r) const { return r.n + k; }
template <class R> int Outer::Inner::g(const R &r, int z) { return r.n * z; }
template <class R> int Outer::h(const R &r) const { return in.f(r) * 100 + Inner::g(r, 3); }
template <class T> int Outer::sz(const T &t) const { return (int)sizeof(T) + (int)sizeof(t.n); }
struct Base { virtual int id() const { return 1; } virtual ~Base() {} template <class R> int vis(const R &r) const; };
struct Der : Base { int id() const { return 2; } };
template <class R> int Base::vis(const R &r) const { return id() * 10 + r.n; }
int main() {
    Outer o; o.in.k = 7;
    Raw r; r.n = 2;
    Fat f; f.n = 4;
    Der d;
    const Base &b = d;
    std::printf("%d %d %d %d %d %d %d\n", o.h(r), o.h(f), o.sz(r), o.sz(f), o.sz(42), b.vis(r), Base().vis(f));
    return 0;
}
