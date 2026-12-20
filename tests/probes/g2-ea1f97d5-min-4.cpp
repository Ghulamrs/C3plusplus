#include <cstdio>
struct Raw { int n; };
struct C {
    int bias;
    template <class R> int copy(const R &r, int scale = 2) const;
};
template <class R> int C::copy(const R &rec, int k) const { return (rec.n + bias) * k; }
int main() {
    C c; c.bias = 4;
    Raw raw; raw.n = 3;
    std::printf("%d %d\n", c.copy(raw), c.copy(raw, 10));
    return 0;
}
