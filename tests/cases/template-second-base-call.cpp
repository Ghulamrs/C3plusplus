// A class template's member calling its second base's function by bare name: `Pad` is not dependent, so unqualified
// lookup at the definition searches it ([temp.dep]/3 leaves out only a dependent base) - as in a plain class.
extern "C" int printf(const char *, ...);

struct Counter { int n; int seen() const { return n; } };
struct Pad { int pad; int padded() const { return pad + 100; } void grow(int k) { pad = pad + k; } };

template <class T> struct Two : Counter, Pad {
    T v;
    int sum() { grow(1); return seen() + padded(); }
};

struct Plain : Counter, Pad {
    int sum() { grow(2); return seen() + padded(); }
};

int main() {
    Two<int> t;
    t.n = 2;
    t.pad = 5;
    t.v = 0;
    Plain p;
    p.n = 3;
    p.pad = 7;
    printf("%d %d\n", t.sum(), p.sum());
    return 0;
}
