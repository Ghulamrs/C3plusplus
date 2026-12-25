// `out[i] = peek(i)`: a class element assigned from the class's own member, which returns a reference - const, or one that
// writes - by the copy assignment of a plain class, of one with an operator= of its own and of one the ledger counts.
#include "lifetime.h"

struct Point { int x, y; };
struct Money {
    int cents;
    Money() : cents(0) {}
    explicit Money(int c) : cents(c) {}
    Money &operator=(const Money &o) { cents = o.cents + 1; return *this; }
};
struct Text {
    char *s;
    int n;
    static char *copyOf(const char *from, int n) { char *p = new char[n + 1]; for (int i = 0; i < n; i++) p[i] = from[i]; p[n] = 0; return p; }
    explicit Text(int k) : s(copyOf("abcdefgh", k)), n(k) { lfBuilt(this, "Text"); }
    Text() : s(copyOf("", 0)), n(0) { lfBuilt(this, "Text"); }
    Text(const Text &o) : s(copyOf(o.s, o.n)), n(o.n) { lfBuilt(this, "Text"); }
    Text &operator=(const Text &o) { if (this != &o) { delete[] s; s = copyOf(o.s, o.n); n = o.n; } return *this; }
    ~Text() { lfGone(this, "Text"); delete[] s; }
};

template <class T> class Ring {
    T slots_[4];
    int head_, n_;
public:
    Ring() : head_(0), n_(0) {}
    void push(const T &v) { slots_[(head_ + n_) % 4] = v; if (n_ < 4) n_++; else head_ = (head_ + 1) % 4; }
    const T &peek(int i) const { return slots_[(head_ + i) % 4]; }
    T &at(int i) { return slots_[(head_ + i) % 4]; }
    int count() const { return n_; }
    void copyTo(T *out) const { for (int i = 0; i < n_; i++) out[i] = peek(i); }
    void swapEnds() {
        T last = at(n_ - 1);
        at(n_ - 1) = at(0);
        at(0) = last;
    }
    void first(T &out) const { out = peek(0); }
    void firstTo(T *out) { *out = at(0); }
};

const Money &dearer(const Money &a, const Money &b) { return a.cents < b.cents ? b : a; }
const Point &dearer(const Point &a, const Point &b) { return a.x < b.x ? b : a; }
const Text &dearer(const Text &a, const Text &b) { return a.n < b.n ? b : a; }
template <class T> void best(T *out, const T *in, int n) {     // the same from a function the binding's argument finds
    T held = in[0];
    for (int i = 1; i < n; i++) { out[i] = dearer(held, in[i]); held = dearer(in[i], held); }
    out[0] = dearer(held, held);
}

int main() {
    lfWatch();
    Ring<Point> p;
    for (int i = 0; i < 6; i++) { Point q = { i, i * i }; p.push(q); }
    Point ps[4], one;
    p.copyTo(ps);
    p.first(one);
    printf("points %d %d %d %d\n", ps[0].x, ps[3].y, one.x, p.count());
    p.swapEnds();
    p.firstTo(&one);
    printf("points %d %d\n", one.x, p.peek(3).x);
    Ring<Money> m;
    m.push(Money(10));
    m.push(Money(20));
    Money ms[2], got;
    m.copyTo(ms);
    m.first(got);
    printf("money %d %d %d\n", ms[0].cents, ms[1].cents, got.cents);
    Money costs[3];
    best(costs, ms, 2);
    printf("best %d %d\n", costs[0].cents, costs[1].cents);
    m.firstTo(&got);
    printf("money %d\n", got.cents);
    Ring<Text> t;
    for (int i = 1; i < 8; i++) t.push(Text(i));
    Text ts[4], w;
    t.copyTo(ts);
    t.first(w);
    t.swapEnds();
    printf("text %s %s %s %s\n", ts[0].s, ts[3].s, w.s, t.peek(0).s);
    Text most[4];
    best(most, ts, 4);
    best(ps, ps, 1);
    printf("best %s %s %d\n", most[0].s, most[1].s, ps[0].x);
    Ring<int> n;
    n.push(4);
    n.push(5);
    int ns[2];
    n.copyTo(ns);
    n.swapEnds();
    printf("ints %d %d %d\n", ns[0], ns[1], n.peek(0));
    return 0;
}
