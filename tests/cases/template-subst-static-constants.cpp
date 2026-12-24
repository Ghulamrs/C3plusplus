// A static local's value through const locals of the body, a `sizeof` and a cast over the parameters: one object for each
// binding, its value the binding's (cx-m87ag); a `case` through such a const local; and what is initialised at run time, which is not.
extern "C" int printf(const char *, ...);

struct Wide { char c[24]; };
int seen = 0;
int next() { return ++seen; }

template <int N> int folded() {
    const int a = N + 1;
    const int b = a * 2;
    static int s = b + 44;
    return ++s;
}
template <class T> int bytesOf() {
    const unsigned k = sizeof(T);
    static const int bytes = k * 8;
    return bytes * 10;
}
template <class T> int narrowed() {
    static int narrow = (T)300 != 300;
    return narrow++;
}
template <int N> int atRun() {
    const int k = next() + N;
    static int s = k;
    return s++;
}
template <class T> int chosen(unsigned n) {
    const unsigned k = sizeof(T);
    switch (n) { case k: return 1; case k + 1: return 2; default: return 0; }
}
template <int N> struct Box {
    int both() const {
        const int k = N * 3;
        static int s = k;
        return s += k;
    }
};
int main() {
    const int p = folded<3>(), q = folded<3>(), r = folded<-4>();
    printf("%d %d %d\n", p, q, r);
    const int t = bytesOf<int>() + narrowed<int>(), u = bytesOf<char>() + narrowed<char>(), v = bytesOf<char>() + narrowed<char>();
    printf("%d %d %d\n", t, u, v);
    const int j = atRun<10>(), k = atRun<10>(), l = atRun<20>();
    printf("%d %d %d %d\n", j, k, l, seen);
    printf("%d %d %d %d\n", chosen<int>(4), chosen<int>(5), chosen<Wide>(24), chosen<char>(4));
    Box<2> x;
    Box<5> y;
    const int m = x.both(), n = x.both(), o = y.both();
    printf("%d %d %d\n", m, n, o);
    return 0;
}
