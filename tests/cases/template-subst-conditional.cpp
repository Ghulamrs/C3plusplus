// R5-g: `c ? a : b` in a class template's member bodies, made from its two arms typed under the binding - scalar arms of one
// type, arithmetic arms by the usual conversions, pointer arms, void arms, an lvalue of scalars assigned through, a nested one;
// class arms (an lvalue of one class, a prvalue) replay by name, on the ledger.
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct L { int v; L(); L(const L &o); ~L(); };
L::L() : v(0) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

static int said;
static void say(int n) { said += n; printf("say %d\n", n); }

template <class T> struct Box {
    T a_, b_;
    T *p_, *q_;
    T big() const { return a_ > b_ ? a_ : b_; }
    double mix(bool c) const { return c ? a_ : 2.5; }
    long long wide(bool c) const { return c ? a_ : 7LL; }
    T *pick(bool c) const { return c ? p_ : q_; }
    void set(bool c, T v) { (c ? a_ : b_) = v; }
    void tell(bool c) const { c ? say(1) : say(2); }
    int count(int n) const { return n > 0 ? n : -n; }
    T nested(int k) const { return k == 0 ? a_ : k == 1 ? b_ : *p_; }
};

template <class T> struct Pair {
    T x_, y_;
    int pick(bool c) const { const T &r = c ? x_ : y_; return r.v; }
    int fresh(bool c) const { return (c ? x_ : T()).v; }
};

int main() {
    lfWatch();
    int xs[2] = { 10, 20 };
    Box<int> bi;
    bi.a_ = 3; bi.b_ = 9; bi.p_ = &xs[0]; bi.q_ = &xs[1];
    printf("%d %.1f %lld\n", bi.big(), bi.mix(true), bi.wide(false));
    printf("%d %d\n", *bi.pick(true), *bi.pick(false));
    bi.set(false, 4);
    printf("%d %d\n", bi.a_, bi.b_);
    bi.tell(true);
    bi.tell(false);
    printf("%d %d %d %d\n", bi.count(-5), bi.nested(1), bi.nested(2), said);
    double ds[2] = { 1.5, 2.5 };
    Box<double> bd;
    bd.a_ = 0.25; bd.b_ = -1.0; bd.p_ = &ds[0]; bd.q_ = &ds[1];
    printf("%.2f %.2f %lld\n", bd.big(), bd.mix(false), bd.wide(true));
    printf("%.1f %.1f\n", *bd.pick(false), bd.nested(2));
    bd.set(true, 6.5);
    printf("%.2f %.2f\n", bd.a_, bd.b_);
    Box<char> bc;
    bc.a_ = 'a'; bc.b_ = 'z'; bc.p_ = 0; bc.q_ = 0;
    printf("%c %d %.1f\n", bc.big(), bc.count(3), bc.mix(true));
    {
        Pair<L> pl;
        pl.x_.v = 1; pl.y_.v = 2;
        printf("%d %d %d %d\n", pl.pick(true), pl.pick(false), pl.fresh(false), pl.fresh(true));
    }
    return 0;
}
