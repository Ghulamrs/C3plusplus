// Two member templates apart in const alone: the object's const decides ([over.match.funcs]/4, [over.ics.rank]/3), deduced
// or with a written list, through an object, a reference, a pointer, `this` and a base; a const object sees the const one alone.
#include <cstdio>
struct Walker {
    int xs[3];
    template <class V> int each(V v) const { return v + xs[0]; }
    template <class V> int each(V v) { return v + 100 * xs[0]; }
    template <class T> T as() const { return static_cast<T>(xs[1]); }
    template <class T> T as() { return static_cast<T>(-xs[1]); }
    template <class T> int one(T t) const { return t + 7; }
    template <class T> int ref(T &t) { return t + 1; }
    template <class T> int ref(const T &t) const { return t + 2; }
    int inConst() const { return each(1); }
    int inPlain() { return each(1); }
    int thisConst() const { return this->as<int>(); }
    int thisPlain() { return this->as<int>(); }
};
struct Derived : Walker {};
template <class N> struct Holder {
    N n;
    template <class T> int get(T t) { return n + t; }
    template <class T> int get(T t) const { return n - t; }
};
template <class W> int through(W &w) { return w.each(2); }
int main() {
    Walker w = { { 1, 2, 3 } };
    const Walker &c = w;
    Walker *p = &w;
    const Walker *q = &w;
    std::printf("%d %d %d %d\n", c.each(1), w.each(1), p->each(1), q->each(1));
    std::printf("%d %d %d %d\n", c.as<int>(), w.as<int>(), c.one(1), w.one(1));
    std::printf("%d %d %d %d\n", w.inConst(), w.inPlain(), w.thisConst(), w.thisPlain());
    int k = 5;
    const int j = 6;
    std::printf("%d %d %d %d\n", w.ref(k), c.ref(k), c.ref(j), c.ref(9));
    Derived d;
    d.xs[0] = 4, d.xs[1] = 5, d.xs[2] = 6;
    const Derived &e = d;
    std::printf("%d %d %d %d\n", d.each(1), e.each(1), d.as<int>(), e.as<int>());
    Holder<int> h = { 10 };
    const Holder<int> &g = h;
    std::printf("%d %d %d %d\n", h.get(3), g.get(3), through(w), through(c));
    return 0;
}
