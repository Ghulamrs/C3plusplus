// R5 (m8r5e13): the injected-class-name called in a member of a class template - `Box(o).swap(*this)`, std::function's
// operator= - a temporary of the bound class itself, copied from `o` and destroyed at the full expression's end.
#include "lifetime.h"

template <class T> struct Box {
    T v_;
    explicit Box(T x) : v_(x) { lfBuilt(this, "Box"); }
    Box(const Box &o) : v_(o.v_) { lfBuilt(this, "Box"); printf("copy %d\n", (int)o.v_); }
    ~Box() { lfGone(this, "Box"); }
    void swap(Box &o) { T t = v_; v_ = o.v_; o.v_ = t; }
    Box &operator=(const Box &o) { Box(o).swap(*this); return *this; }
};

int main() {
    lfWatch();
    {
        Box<int> a(1), b(2);
        a = b;
        printf("%d %d\n", a.v_, b.v_);
        Box<double> c(1.5), d(2.5);
        c = d;
        printf("%g %g\n", c.v_, d.v_);
        b = Box<int>(7);
        printf("%d\n", b.v_);
    }
    return 0;
}
