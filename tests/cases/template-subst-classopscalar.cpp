// R5-d: a binary operator over a class's object and a scalar local by name - `a == b` with b a `const C *`, `w < n` with n an
// int - by a function template that deduces for the pair (requestCall) or an ordinary operator taking the scalar by value.
#include "lifetime.h"

template <class C> struct Str { const C *s; };

template <class C> bool operator==(const Str<C> &a, const C *b) {
    int i = 0;
    while (a.s[i] != 0 && a.s[i] == b[i]) i++;
    return a.s[i] == b[i];
}
template <class C> bool operator!=(const Str<C> &a, const C *b) { return !(a == b); }
template <class C> bool operator!=(const C *a, const Str<C> &b) { return !(b == a); }

struct W { int v; };
bool operator<(const W &w, int n) { return w.v < n; }

struct L { int v; L(); L(const L &o); ~L(); };
L::L() : v(4) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }
bool operator<(const L &l, int n) { return l.v < n; }

template <class T> struct Under {
    T *p_;
    bool below(int n) { return *p_ < n; }
    bool belowAt(int i, int n) { return p_[i] < n; }
};
template <class T> bool less(const T &w, int n) { return w < n; }

int main() {
    lfWatch();
    Str<char> a;
    a.s = "abc";
    const char *x = "abc", *y = "abd";
    printf("%d %d %d %d\n", a != x, a != y, x != a, y != a);
    W ws[2];
    ws[0].v = 3; ws[1].v = 9;
    Under<W> uw;
    uw.p_ = ws;
    printf("%d %d %d %d\n", uw.below(5), uw.belowAt(1, 5), less(ws[0], 2), less(ws[1], 10));
    {
        L l;
        Under<L> ul;
        ul.p_ = &l;
        printf("%d %d %d\n", ul.below(5), ul.belowAt(0, 4), less(l, 5));
    }
    return 0;
}
