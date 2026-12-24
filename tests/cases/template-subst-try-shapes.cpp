// A `try` in a template's body made from its read: handlers of fundamental types and `...`, left by jumps, nested and rethrown.
#include "lifetime.h"

struct L { int v; explicit L(int x); ~L(); };
L::L(int x) : v(x) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

template <class T> T thrower(T t) {
    if (t > 2) throw 7;
    if (t < 0) throw 2.5;
    return t;
}
template <class T> int run(T t) {
    L a(1);
    for (int i = 0; i < 3; i++) {
        L b(2 + i);
        try {
            L c(5);
            T r = thrower<T>(t + i);
            if (i == 1) continue;
            if (r > 0) return static_cast<int>(r) + a.v;
        } catch (int e) {
            L d(6);
            printf("int %d\n", e);
            if (i == 2) break;
        } catch (const double &e) {
            printf("double %.1f\n", e);
        } catch (...) {
            printf("other\n");
        }
    }
    return 9;
}
template <class T> int nested(T t) {
    try {
        try { return static_cast<int>(thrower<T>(t)); } catch (double) { L x(8); throw; }
    } catch (...) { L y(9); return -2; }
}
template <class T> struct Box {
    T v;
    int go() { try { return static_cast<int>(thrower<T>(v)); } catch (int) { return 100; } }
    int again() { try { return go() + static_cast<int>(thrower<T>(v - 1)); } catch (int e) { throw e + 1; } }
};

int main() {
    lfWatch();
    printf("%d\n", run(1));
    printf("%d\n", run(-1));
    printf("%d\n", run(3.0));
    printf("%d\n", nested(-4));
    printf("%d\n", nested(9));
    Box<int> b = { 9 };
    printf("%d\n", b.go());
    try { b.again(); } catch (int e) { printf("caught %d\n", e); }
    Box<double> d = { 1.5 };
    const int g = d.go(), h = d.again();
    printf("%d %d\n", g, h);
    return 0;
}
