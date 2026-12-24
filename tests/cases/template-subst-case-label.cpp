// [stmt.switch]/2: a `case` over the parameters at its value under each binding, and a static local's initialiser over them.
extern "C" int printf(const char *, ...);

enum Op { Add, Sub, Mul };
template <int N> struct Tag { enum { v = N * 3 }; };

template <int N> int nested(int x, int y) {
    switch (x) {
        case N:
            switch (y) { case N: return 1; case N + 1: return 2; default: return 3; }
        case -N: return 4;
        case 100: return 5;
        default: return 6;
    }
}
template <class T> int sized(unsigned n) {
    switch (n) { case sizeof(T): return 1; case sizeof(T) * 2 + 1: return 2; default: return 0; }
}
template <Op O> int chosen(Op o) {
    switch (o) { case O: return 1; default: return 0; }
}
template <class T, int N> int within(long long v) {
    const int k = N + 2;
    switch (v) { case k: return 1; case static_cast<int>(T(N) + T(0.5)): return 2; default: return 0; }
}
template <int N> struct Box {
    enum { own = N, next };
    int pick(char c) const {
        switch (c) { case own: return 1; case next: return 2; case N + 5: return 3; default: return 0; }
    }
    template <int K> int both(int x) const {
        switch (x) { case N * K: return 1; case N - K: return 2; default: return 0; }
    }
};
template <int N> int kept() {
    static const int twice = N * 2;
    static int count = N;
    static unsigned char low = N + 256;
    count += twice;
    return count * 1000 + low;
}
template <class T> int bytes() {
    static const int size = sizeof(T);
    static long total(size * 10);
    return static_cast<int>(++total);
}

int main() {
    printf("%d %d %d %d %d %d\n", nested<3>(3, 3), nested<3>(3, 4), nested<3>(3, 5), nested<3>(-3, 0), nested<7>(100, 0), nested<7>(3, 0));
    printf("%d %d %d %d\n", sized<int>(4), sized<int>(9), sized<char>(3), sized<double>(4));
    printf("%d %d %d\n", chosen<Sub>(Sub), chosen<Sub>(Add), chosen<Mul>(Mul));
    printf("%d %d %d %d\n", within<double, 4>(6), within<double, 4>(4), within<int, 9>(9), within<int, 9>(11));
    Box<4> b;
    Box<60> c;
    printf("%d %d %d %d %d\n", b.pick(4), b.pick(5), b.pick(9), c.pick(61), c.pick(4));
    printf("%d %d %d %d\n", b.both<2>(8), b.both<2>(2), b.both<9>(-5), c.both<2>(8));
    const int a = kept<5>(), d = kept<5>(), e = kept<0>(), f = kept<-3>();
    printf("%d %d %d %d\n", a, d, e, f);
    const int g = bytes<char>(), h = bytes<double>(), i = bytes<char>();
    printf("%d %d %d\n", g, h, i);
    return 0;
}
