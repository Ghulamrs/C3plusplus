// A class template's members initialised in the class over its own parameters, `T low = T(N);`: by a constructor written with a list,
// with another list and with none, by the implicit one, in a nested class with and without one, and in an aggregate's list.
extern "C" int printf(const char *, ...);

enum { Step = 2 };

template <class T, int N> class Gauge {
    T low_ = T(N), high_ = low_ + T(N * Step);
    int width_ = N, ticks_ = 0;
    const T *at_ = &low_;
public:
    struct Tick { T at = T(4); int n = N + 1; };
    struct Mark { int n = N; T at; Mark() : at(T(1)) {} Mark(T a) : n(9), at(a) {} int sum() const { return n + (int)at; } };
    Gauge() {}
    explicit Gauge(T low) : low_(low) { ticks_ = 1; }
    Gauge(T low, int width) : low_(low), width_(width) {}
    T span() const { return high_ - low_; }
    T low() const { return *at_; }
    int width() const { return width_ * 10 + ticks_; }
    T tick() const { Tick t; return t.at + T(t.n); }
    int marks() const { Mark a, b(T(3)); return a.sum() * 100 + b.sum(); }
};

template <class T> struct Plain { T t = T(Step); unsigned size = sizeof(T) == 1 ? 1 : 2; double half = double(Step) / 4; };
template <class T, int N> struct Listed { int id; int bound = N; T first = T(N) / 2; };

int main() {
    Gauge<int, 3> a, b(5), c(7, 8);
    Gauge<double, 2> d;
    printf("%d %d %d\n", a.low(), a.span(), a.width());
    printf("%d %d %d\n", b.low(), b.span(), b.width());
    printf("%d %d %d\n", c.low(), c.span(), c.width());
    printf("%.1f %.1f %d %.1f %d\n", d.low(), d.span(), d.width(), d.tick(), d.marks());
    printf("%d %d\n", a.tick(), a.marks());
    Plain<char> p;
    Plain<short> q;
    printf("%d %u %.1f %d %u\n", p.t, p.size, p.half, q.t, q.size);
    Listed<double, 5> l;
    l.id = 1;
    printf("%d %d %.1f\n", l.id, l.bound, l.first);
    return 0;
}
