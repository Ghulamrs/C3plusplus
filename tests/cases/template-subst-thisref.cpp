// R5-c: a class template's member calling its own members by name on `this` over reference parameters - `T &`, `const T &`,
// a class's `const Box &` - each binding a local lvalue as it is, made from the read under -templates=subst; a temporary
// bound to a `const T &` and a class taken by value are refused by name and replay; `pick(total)` and `twice(total)`, a
// type-dependent argument, are ranked under the binding.
extern "C" int printf(const char *, ...);

struct Box { int w; };

template <class T> struct Acc {
    T total;
    int boxes;
    void reset() { total = 0; boxes = 0; }
    void addTo(T &out, const T &v) const { out = out + v + total; }
    void take(const Box &b) { boxes = boxes + b.w; }
    void byValue(Box b) { boxes = boxes + b.w * 10; }
    T run(T v) { T out = 0; addTo(out, v); Box b; b.w = 3; take(b); return out; }
    T lit() { T out = 1; addTo(out, 2); return out; }
    int copied() { Box b; b.w = 2; byValue(b); return boxes; }
    int pick(int) const { return 1; }
    int pick(double) const { return 2; }
    int which() const { return pick(total); }
    T twice(T x) const { return x + x; }
    T tw() const { return twice(total); }
};

int main() {
    Acc<int> a;
    Acc<double> d;
    a.reset();
    d.reset();
    a.total = 1;
    d.total = 0.5;
    int x = a.run(4);
    double y = d.run(2.0);
    int z = a.lit();
    int c = a.copied();
    printf("%d %g %d %d %d %d %d %d %g\n", x, y, z, d.boxes, c, a.which(), d.which(), a.tw(), d.tw());
    return 0;
}
