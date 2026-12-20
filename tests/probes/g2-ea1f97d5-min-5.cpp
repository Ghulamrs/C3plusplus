#include <cstdio>
struct Raw { int n; };
struct C {
    template <class R> int which(const R &r) const;
    template <class R> int which(const R &r);
};
template <class R> int C::which(const R &r) const { return r.n + 10; }
template <class R> int C::which(const R &r) { return r.n + 20; }
int main() {
    C c;
    const C &cc = c;
    Raw raw; raw.n = 1;
    std::printf("%d %d\n", cc.which(raw), c.which(raw));
    return 0;
}
