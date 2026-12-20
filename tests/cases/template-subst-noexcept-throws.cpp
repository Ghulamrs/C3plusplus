// R5 (m8r5e11): a noexcept member of a class template whose deduced call may throw - made from its read with [except.spec]/9's
// wrap where the body lays no pads (scaled, bumped, swapped), and without it where a destructible local or a try lays them
// or on Microsoft, which wraps none.
#include "lifetime.h"

struct L { int v; L(); ~L(); };
L::L() : v(1) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

template <class T> T scale(const T &a, int k) {
    if (k < 0) throw k;
    return a * k;
}
template <class T> void bump(T &a) { a += 1; }
template <class T> void swapIn(T &a, T &b) { T t = a; a = b; b = t; }

template <class T> struct Cell {
    T v, w;
    T scaled(int k) const noexcept { return scale(v, k); }
    void bumped() noexcept { bump(v); bump(w); }
    void swapped() noexcept { swapIn(v, w); }
    T held(int k) noexcept { L l; return scale(v, k + l.v); }
    T caught(int k) noexcept { try { return scale(w, k); } catch (int e) { return static_cast<T>(e); } }
};

int main() {
    lfWatch();
    Cell<int> ci;
    ci.v = 3, ci.w = 5;
    printf("%d\n", ci.scaled(4));
    ci.bumped();
    ci.swapped();
    printf("%d %d\n", ci.v, ci.w);
    const int h = ci.held(1);
    printf("%d %d\n", h, ci.caught(-7));
    Cell<double> cd;
    cd.v = 1.5, cd.w = 0.25;
    cd.bumped();
    cd.swapped();
    const double g = cd.held(0);
    printf("%.2f %.2f %.2f\n", cd.scaled(2), g, cd.caught(-2));
    return 0;
}
