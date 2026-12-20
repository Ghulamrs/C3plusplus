#include <cstdio>
#include <utility>
int cp = 0, mv = 0, dt = 0, sw = 0;
template <class T> struct Slot {
    T *p;
    Slot() : p(0) {}
    explicit Slot(T v) : p(new T(v)) {}
    Slot(const Slot &o) : p(o.p ? new T(*o.p) : 0) { cp++; }
    Slot(Slot &&o) : p(o.p) { o.p = 0; mv++; }
    ~Slot() { delete p; dt++; }
    void swap(Slot &o) { T *t = p; p = o.p; o.p = t; sw++; }
    Slot &operator=(const Slot &o) { Slot(o).swap(*this); return *this; }
    Slot &operator=(Slot &&o) { Slot(std::move(o)).swap(*this); return *this; }
    template <class F> Slot &operator=(F f) { Slot(std::move(f)).swap(*this); return *this; }
    template <class F> Slot &assign2(F f, F g) { Slot(std::move(f)).swap(*this); Slot(std::move(g)).swap(*this); return *this; }
    T get() const { return p ? *p : T(); }
};
struct W { int v; W(int x = 0) : v(x) {} };
int main() {
    int r[6];
    {
        Slot<int> a, b(5), c;
        a = 3; r[0] = a.get();
        a = b; r[1] = a.get();
        c = std::move(b); r[2] = c.get() * 10 + b.get();
        a.assign2(8, 9); r[3] = a.get();
        Slot<double> d; d = 2.5; d = 1; r[4] = (int)(d.get() * 10);
        Slot<W> w; w = W(6); w = 7; r[5] = w.get().v;
    }
    std::printf("%d %d %d %d %d %d\n", r[0], r[1], r[2], r[3], r[4], r[5]);
    std::printf("%d %d %d %d\n", cp, mv, dt, sw);
    return 0;
}
