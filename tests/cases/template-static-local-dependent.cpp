// [stmt.dcl]/4: a static local of a type parameter's type is one object of each instance's own: zeroed, given `T()`, `T(3)` or a
// number, an array over a value parameter, a pointer; and one built the first time, from an argument or of a class.
extern "C" int printf(const char *, ...);

template <class T> T next() { static T v = T(); v = v + 1; return v; }
template <class T> T from() { static T v = 7; v += 2; return v; }
template <class T> T cast(int by) { static T v(T(300)); v = static_cast<T>(v + by); return v; }
template <class T> int calls(T x) { static T last; int same = last == x; last = x; return same; }
template <class T, int N> T ring(T x) {
    static T held[N];
    static int at;
    T out = held[at];
    held[at] = x;
    at = (at + 1) % N;
    return out;
}
template <class T> T *swap(T *p) { static T *was = 0; T *out = was; was = p; return out; }
template <class T> T first(T x) { static T v = x; return v; }

struct Pair { int a, b; };
template <class T> int filled(int n) { static T p = { 30, 4 }; p.b += n; return p.a + p.b; }
template <class T> int zeroed(int n) { static T p; p.b += n; return p.a + p.b; }

template <class T> struct Meter {
    T step(T by) { static T sum = T(); sum += by; return sum; }
    static T peak(T x) { static T most = T(-5); if (x > most) most = x; return most; }
};

int main() {
    next<int>(), next<double>(), next<double>();
    int i = next<int>();
    double d = next<double>();
    printf("%d %.1f\n", i, d);
    from<int>(), from<float>();
    i = from<int>(), d = from<float>();
    printf("%d %.1f\n", i, d);
    i = cast<unsigned char>(1), d = cast<double>(1);
    printf("%d %.1f %d\n", i, d, cast<short>(2));
    i = calls(0);
    int j = calls(4), k = calls(4), l = calls('a');
    printf("%d %d %d %d\n", i, j, k, l);
    for (int q = 1; q < 6; q++) { i = ring<int, 3>(q); d = ring<double, 2>(q * 1.5); printf("%d %.1f ", i, d); }
    printf("\n");
    swap(&i);
    printf("%d %d\n", swap(&j) == &i, swap(&d) == 0);
    first(5);
    printf("%d %.1f\n", first(6), first(2.5));
    filled<Pair>(1), zeroed<Pair>(1);
    i = filled<Pair>(2), j = zeroed<Pair>(2);
    printf("%d %d\n", i, j);
    Meter<int> m;
    Meter<double> n;
    m.step(3), n.step(0.5);
    i = m.step(4), d = n.step(0.25);
    printf("%d %.2f\n", i, d);
    Meter<int>::peak(-9), Meter<double>::peak(-2.5);
    i = Meter<int>::peak(-8), d = Meter<double>::peak(-3);
    printf("%d %.1f\n", i, d);
    return 0;
}
