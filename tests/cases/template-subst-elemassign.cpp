// R5-d step 12: `=` to an element of a call (`*at() = x`, `at()[i] = x`) and of a member (`b.p_[i] = *b.p_`, `this->p_[i]`)
// over a bound class, by copyAssignFor's operator= or the class's bytes; and `!(a == b)` over two `const Vec<T> &`, T a class.
#include "lifetime.h"

int assigned = 0;
struct L { int v; L(); L(const L &o); L &operator=(const L &o); ~L(); };
L::L() : v(1) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L &L::operator=(const L &o) { v = o.v; assigned++; return *this; }
L::~L() { lfGone(this, "L"); }
struct P { int a, b; };
bool operator==(const P &x, const P &y) { return x.a == y.a && x.b == y.b; }

template <class T> struct Box {
    T *p_;
    T *at() { return p_; }
    void setFirst(const T &x) { *at() = x; }
    void setAt(int i, const T &x) { at()[i] = x; }
    void setThis(int i, const T &x) { this->p_[i] = x; }
};
template <class B> void copyFirst(B &b, int i) { b.p_[i] = *b.p_; }

template <class T> struct Vec { T *d; int n; };
template <class T> bool operator==(const Vec<T> &a, const Vec<T> &b) {
    if (a.n != b.n) return false;
    for (int i = 0; i < a.n; i++)
        if (!(a.d[i] == b.d[i])) return false;
    return true;
}
template <class T> bool operator!=(const Vec<T> &a, const Vec<T> &b) { return !(a == b); }

int main() {
    lfWatch();
    {
        L ls[3];
        L x;
        x.v = 7;
        Box<L> b;
        b.p_ = ls;
        b.setFirst(x);
        x.v = 8;
        b.setAt(1, x);
        x.v = 9;
        b.setThis(2, x);
        printf("%d %d %d %d\n", ls[0].v, ls[1].v, ls[2].v, assigned);
        copyFirst(b, 2);
        printf("%d %d\n", ls[2].v, assigned);
    }
    P ps[2] = { { 1, 2 }, { 3, 4 } };
    P q = { 5, 6 };
    Box<P> bp;
    bp.p_ = ps;
    bp.setFirst(q);
    bp.setThis(1, q);
    copyFirst(bp, 1);
    printf("%d %d %d %d\n", ps[0].a, ps[0].b, ps[1].a, ps[1].b);
    P r[2] = { { 5, 6 }, { 5, 6 } };
    Vec<P> va = { ps, 2 }, vb = { r, 2 }, vc = { r, 1 };
    printf("%d %d %d\n", va != vb, va != vc, vb == va);
    return 0;
}
