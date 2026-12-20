#include <cstdio>
static int copies, dtors;
struct Val {
    int v;
    Val(int x) : v(x) {}
    Val(const Val &o) : v(o.v) { copies++; }
    ~Val() { dtors++; }
};
struct Raw { int n; Val val; Raw() : n(2), val(9) {} };
struct Maker {
    int bias;
    template <class R> Val make(const R &r) const;
    template <class R> Val pass(const R &r, Val v) const;
    template <class R> const Val &pick(const R &r) const;
    template <class R> int count(const R *first, const R *last) const;
    Maker() : bias(0) {}
};
template <class R> Val Maker::make(const R &r) const { Val out(r.n + bias); return out; }
template <class R> Val Maker::pass(const R &r, Val v) const { v.v += r.n; return v; }
template <class R> const Val &Maker::pick(const R &r) const { return r.val; }
template <class R> int Maker::count(const R *first, const R *last) const { int n = 0; for (; first != last; ++first) n += first->n; return n + bias; }
int main() {
    Raw raw;
    Raw arr[3];
    arr[1].n = 5;
    Maker m; m.bias = 6;
    Val a = m.make(raw);
    Val b = m.pass(raw, a);
    const Val &c = m.pick(raw);
    std::printf("%d %d %d %d %d c%d d%d\n", m.bias, a.v, b.v, c.v, m.count(arr, arr + 3), copies, dtors);
    return 0;
}
