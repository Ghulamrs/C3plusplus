// R5-c: `b.end()` and `b.begin()` on a bound class's member, as include/__tree and vector call them - the non-const twin for a
// non-const object, the const one in a const member, each returning a class (the call's temporary).
#include <stdio.h>

template <class T> struct It { T *p; };

template <class T> struct Box {
    T d_[3];
    It<T> begin() { It<T> i; i.p = d_; return i; }
    It<T> end() { It<T> i; i.p = d_ + 3; return i; }
    It<const T> begin() const { It<const T> i; i.p = d_; return i; }
    It<const T> end() const { It<const T> i; i.p = d_ + 3; return i; }
};

template <class T> struct Holder {
    Box<T> b;
    int span() { It<T> e = b.end(); It<T> s = b.begin(); return static_cast<int>(e.p - s.p); }
    T sum() const { It<const T> s = b.begin(); It<const T> e = b.end(); T t = 0; for (const T *q = s.p; q != e.p; q++) t += *q; return t; }
    void twice() { It<T> s = b.begin(); for (T *q = s.p; q != b.end().p; q++) *q = *q * 2; }
};

int main() {
    Holder<int> h;
    for (int i = 0; i < 3; i++) h.b.d_[i] = i + 4;
    printf("%d %d\n", h.span(), h.sum());
    h.twice();
    printf("%d\n", h.sum());
    Holder<double> d;
    for (int i = 0; i < 3; i++) d.b.d_[i] = 0.5 * i;
    printf("%d %.1f\n", d.span(), d.sum());
    return 0;
}
