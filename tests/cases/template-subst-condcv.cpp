// A member of a class template passing `?:` of two lvalue arms to a function template, as basic_string's compareUnits:
// one type of two consts (an lvalue of the const one, [expr.cond]/4), and two types (a prvalue, /6).
#include <stdio.h>

template <class C> int cmpn(const C *a, const C *b, unsigned n) {
    for (unsigned i = 0; i < n; i++)
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return 0;
}
template <class U> int isConst(U &) { return 0; }
template <class U> int isConst(const U &) { return 1; }
template <class U> U twice(U x) { return x + x; }
template <class U> int far(U p) { return p[1]; }

template <class T> struct Seq {
    T v[4];
    unsigned len_;
    short w;
    int units(const T *s, unsigned n) const { return cmpn(v, s, len_ < n ? len_ : n); }
    int which(unsigned n) const { return isConst(len_ < n ? len_ : n); }
    int wide(int k) const { return twice(k < 0 ? w : k); }
    int peek(int *q, bool b) const { const T *p = v; return far(b ? p : q); }
};

int main() {
    Seq<int> s;
    int o[4] = { 0, 3, 7, 9 };
    s.len_ = 3; s.w = 5;
    for (int i = 0; i < 4; i++) s.v[i] = i * 3;
    printf("%d %d %d\n", s.units(o, 2), s.units(o, 3), s.units(o, 9));
    printf("%d %d\n", s.which(2), s.which(9));
    printf("%d %d\n", s.wide(-1), s.wide(4));
    printf("%d %d\n", s.peek(o, true), s.peek(o + 1, false));
    return 0;
}
