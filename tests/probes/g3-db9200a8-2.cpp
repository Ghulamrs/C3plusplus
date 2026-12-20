#include <cstdio>
int begins = 0, ends = 0, cp = 0, gone = 0;
struct It { const int *p; bool operator!=(const It &o) const { return p != o.p; } It &operator++() { ++p; return *this; } const int &operator*() const { return *p; } };
struct Seq {
    int a[4]; int n;
    Seq() : n(0) {}
    Seq(const Seq &o) : n(o.n) { for (int i = 0; i < n; i++) a[i] = o.a[i]; cp++; }
    ~Seq() { gone++; }
    It begin() const { begins++; It i = { a }; return i; }
    It end() const { ends++; It i = { a + n }; return i; }
};
struct Free { int a[3]; };
const int *begin(const Free &f) { begins += 100; return f.a; }
const int *end(const Free &f) { ends += 100; return f.a + 3; }
struct Holder { Seq vals; Free fr; Seq get() const { return vals; } const Seq &ref() const { return vals; } Seq *ptr; Holder *self; int raw[2][2]; };
struct Base { Seq vals; }; struct Der : Base { int extra; };
struct Sum {
    int scale;
    template <class R> int member(const R &r) const { int t = 0; for (const int &x : r.vals) t += x * scale; return t; }
    template <class R> int freeFn(const R &r) const { int t = 0; for (int x : r.fr) t += x; return t; }
    template <class R> int call(const R &r) const { int t = 0; for (int x : r.get()) t += x; return t; }
    template <class R> int cref(const R &r) const { int t = 0; for (int x : r.ref()) t += x; return t; }
    template <class R> int arrow(const R &r) const { int t = 0; for (int x : *r.ptr) t += x; for (int x : r.self->vals) t += x * 10; for (int x : r.self->self->vals) t += x * 100; return t; }
    template <class R> int twoD(const R &r) const { int t = 0; for (int x : r.raw[1]) t = t * 10 + x; return t; }
    template <class R> int twice(const R &r) const { int t = 0; for (int x : r.vals) for (int y : r.vals) t += x * y; return t; }
    template <class R> int local(const R &r) const { Seq c = r.vals; int t = 0; for (int x : c) t += x; return t; }
};
int main() {
    int r[9], alive;
    {
        Holder h; h.vals.n = 3; h.vals.a[0] = 1; h.vals.a[1] = 2; h.vals.a[2] = 4; h.fr.a[0] = 5; h.fr.a[1] = 6; h.fr.a[2] = 7; h.ptr = &h.vals; h.self = &h; h.raw[0][0] = 1; h.raw[0][1] = 2; h.raw[1][0] = 3; h.raw[1][1] = 4;
        Der d; d.vals = h.vals; d.vals.a[0] = 9; Sum s; s.scale = 2;
        int c0 = cp;
        r[0] = s.member(h); r[1] = s.freeFn(h); r[8] = cp - c0; r[2] = s.call(h); r[3] = s.cref(h); r[4] = s.arrow(h); r[5] = s.twoD(h); r[6] = s.twice(h); r[7] = s.member(d) + s.local(h);
    }
    alive = gone - cp;
    for (int i = 0; i < 9; i++) std::printf("%d ", r[i]);
    std::printf("\n%d %d %d\n", begins, ends, alive);
    return 0;
}
