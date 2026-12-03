// R5-d step 13: `*a`, a over a bound class with an overloaded operator* - a const member returning a reference to a scalar,
// a non-const one written through, and a free one by value - each the one chooseOperator picks, as the read's.
#include "lifetime.h"

struct It { int *p; const int &operator*() const; int &operator*(); };
const int &It::operator*() const { return *p; }
int &It::operator*() { return *p; }

struct Box { int v; };
int operator*(const Box &b) { return b.v * 10; }

template <class I> int first(const I &it) { return *it; }
template <class I> void put(I &it, int v) { *it = v; }
template <class I> int twice(I &it) { return *it + *it; }
template <class T> T dbl(T v) { return v + v; }
template <class I> int pass(const I &it) { return dbl(*it); }     // step 14: `*it` as a template call's argument

template <class T> struct Hold {
    T t_;
    T *q_;
    int get() const { return *t_; }
    int through() { return *(*q_) + 1; }
};

int main() {
    lfWatch();
    int a[3] = {4, 5, 6};
    It it;
    it.p = a + 1;
    printf("%d %d\n", first(it), twice(it));
    put(it, 9);
    printf("%d %d %d\n", a[0], a[1], a[2]);
    Box b;
    b.v = 7;
    printf("%d %d\n", first(b), twice(b));
    Hold<It> h;
    h.t_ = it;
    h.q_ = &it;
    printf("%d %d\n", h.get(), h.through());
    Hold<Box> hb;
    hb.t_ = b;
    hb.q_ = &b;
    printf("%d %d\n", hb.get(), hb.through());
    printf("%d %d\n", pass(it), pass(b));
    return 0;
}
