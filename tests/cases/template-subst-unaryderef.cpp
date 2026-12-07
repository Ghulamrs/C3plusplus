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

// step 15: `*it` returning a reference to a class, `++it` and `it++` of a class iterator.
struct Pt { int x; };
struct PIt { Pt *p; Pt &operator*() const; PIt &operator++(); PIt operator++(int); bool operator!=(const PIt &o) const; };
Pt &PIt::operator*() const { return *p; }
bool PIt::operator!=(const PIt &o) const { return p != o.p; }
PIt &PIt::operator++() { ++p; return *this; }
PIt PIt::operator++(int) { PIt was = *this; ++p; return was; }
int getx(const Pt &q) { return q.x; }
template <class I> int walk(I &it) { ++it; it++; return getx(*it); }
template <class I> int step(I &it) { int v = getx(*it); it++; return v + getx(*it); }
// step 16: `it != end` of two bound iterators - a member operator!= and a free one.
bool operator!=(const It &a, const It &b) { return a.p != b.p; }
template <class I> int span(I &it, const I &end) { int n = 0; while (it != end) { n += getx(*it); ++it; } return n; }
template <class I> int differ(const I &a, const I &b) { return a != b ? 1 : 0; }
// ... and `it != end()`, its right a call's iterator by value: a free function's, a class template's member's.
Pt *gp;
PIt endAt(int n) { PIt e; e.p = gp + n; return e; }
template <class I> int upto(I &it, int n) { int k = 0; while (it != endAt(n)) { ++it; k++; } return k; }
template <class T> struct Seq {
    Pt *b;
    int n;
    T end() const { T t; t.p = b + n; return t; }
    int len(T &it) const { int k = 0; while (it != end()) { ++it; k++; } return k; }
};
template <class C, class I> int over(const C &c, I it) { int k = 0; while (it != c.end()) { ++it; k++; } return k; }     // `c.end()`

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
    Pt ps[5] = {{1}, {2}, {3}, {4}, {5}};
    PIt pi;
    pi.p = ps;
    const int w = walk(pi);
    const int sv = step(pi);
    printf("%d %d %d\n", w, sv, getx(*pi));
    PIt e;
    e.p = ps + 5;
    const int sp = span(pi, e);
    It it2;
    it2.p = a;
    printf("%d %d %d %d\n", sp, differ(pi, e), differ(it, it2), differ(pi, pi));
    gp = ps;
    PIt q;
    q.p = ps + 1;
    const int u = upto(q, 4);
    Seq<PIt> sq;
    sq.b = ps;
    sq.n = 5;
    PIt q2;
    q2.p = ps + 2;
    PIt q3;
    q3.p = ps + 1;
    printf("%d %d %d\n", u, sq.len(q2), over(sq, q3));
    return 0;
}
