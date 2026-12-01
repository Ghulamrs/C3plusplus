// R5-c: a class template's member calling a base's function by name on `this` - one public non-virtual direct base at
// offset zero, made from the read under -templates=subst. (A second base's function, `: Counter, Pad`, is refused by the read
// itself - "'padded' was not declared", REF too, where g++ accepts it: owed, not this probe's.)
extern "C" int printf(const char *, ...);

struct Counter { int n; void bump(int k) { n = n + k; } int seen() const { return n; } };

template <class T> struct Bag : Counter {
    T last;
    void reset(T v) { n = 0; last = v; }
    void put(T v) { last = v; bump(1); }
    T twice() const { return last + last + seen(); }
    int both() const { return seen() * 2; }
};

int main() {
    Bag<int> a;
    Bag<double> d;
    a.reset(0);
    d.reset(0.0);
    a.put(3);
    a.put(4);
    d.put(1.5);
    printf("%d %g %d %d\n", a.twice(), d.twice(), a.both(), d.both());
    return 0;
}
