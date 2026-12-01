// R5-c: a class template's member calling a base's function by name on `this` - one public non-virtual direct base at
// offset zero, made from the read under -templates=subst; a base at a nonzero offset is refused by name and replays.
extern "C" int printf(const char *, ...);

struct Counter { int n; void bump(int k) { n = n + k; } int seen() const { return n; } };
struct Pad { int pad; int padded() const { return pad + 100; } };

template <class T> struct Bag : Counter {
    T last;
    void reset(T v) { n = 0; last = v; }
    void put(T v) { last = v; bump(1); }
    T twice() const { return last + last + seen(); }
    int both() const { return seen() * 2; }
};

template <class T> struct Two : Counter, Pad {
    T v;
    int sum() const { return seen() + padded(); }
};

int main() {
    Bag<int> a;
    Bag<double> d;
    a.reset(0);
    d.reset(0.0);
    a.put(3);
    a.put(4);
    d.put(1.5);
    Two<long long> t;
    t.n = 2;
    t.pad = 5;
    t.v = 0;
    printf("%d %g %d %d %d\n", a.twice(), d.twice(), a.both(), d.both(), t.sum());
    return 0;
}
