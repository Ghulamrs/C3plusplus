// A class template's member functions called without their last arguments, [dcl.fct.default] and [temp.inst]/12: each default is
// read in the class, private names included, and evaluated at each call that leaves it out.
#include <cstdio>

enum Order { relaxed, acquire = 2, strict = 5 };
enum class Mode { off, on = 3 };

int calls = 0;
int next() { return ++calls; }

int live = 0;
struct Guard {
    int v;
    Guard(int n);
    Guard(const Guard &g);
    ~Guard();
};
Guard::Guard(int n) : v(n) { live++; }
Guard::Guard(const Guard &g) : v(g.v) { live++; }
Guard::~Guard() { live--; }

struct Pair { int a, b; };

int strict_twice(Order o) { return o * 2; }

template <class T, int N>
class Store {
    static const int hidden = N * 10;
    enum { step = N + 1 };
    static int spare() { return 70 + N; }
    int base_;
public:
    static const unsigned npos = static_cast<unsigned>(-1);
    explicit Store(int base = N);
    int literal(int a, int b = 7, char c = 'x', bool d = true) { return base_ + a + b + c + d; }
    int order(Order o = strict, Mode m = Mode::on) { return static_cast<int>(o) * 10 + static_cast<int>(m); }
    int constant(int a = N * 2 + 1, int b = -N, unsigned size = sizeof(T) * 2) { return a * 100 + b * 10 + static_cast<int>(size); }
    int zero(T t = T(), T u = T(3)) { return static_cast<int>(t) * 10 + static_cast<int>(u); }
    int member(int a = hidden, int b = step, unsigned end = npos) { return a + b + (end == npos ? 1000 : 0); }
    int bound(const int &a = N, const T &b = T()) { return a + static_cast<int>(b); }
    int referred(const unsigned &end = npos) { return end == npos ? 1 : 0; }
    int pointer(const T *p = nullptr, const T *q = 0) { return p == q ? 1 : 2; }
    int floating(double d = 2.5, float f = 1.5f) { return static_cast<int>((d + f) * 10); }
    int braced(Pair p = { N, 4 }) { return p.a * 10 + p.b; }
    int call(int a = next(), int b = spare()) { return a * 100 + b; }
    int guard(Guard g = Guard(N)) { return g.v * 10; }
    int outside(int a, int b = N + 20);
    int closure(int a = [] { return 41; }()) { return a + 1; }
    static int shared(int a = hidden + 1) { return a; }
    template <class U> int inner(U u, int b = N + 5) { return static_cast<int>(u) + b; }

    struct Node {
        int plus(int a = N + 100, int b = hidden) { return a + b; }
    };
};
template <class T, int N> const int Store<T, N>::hidden;
template <class T, int N> const unsigned Store<T, N>::npos;
template <class T, int N> Store<T, N>::Store(int base) : base_(base) {}
template <class T, int N> int Store<T, N>::outside(int a, int b) { return a * 100 + b; }

template <class T>
struct Shape {
    virtual ~Shape();
    virtual int area(int scale = 2 * sizeof(T)) { return scale; }
};
template <class T> Shape<T>::~Shape() {}
template <class T>
struct Square : Shape<T> {
    int area(int scale = 99) { return scale * 3; }
};

template <class... Ts>
struct Many {
    int count(int a = sizeof...(Ts), int b = 6) { return a * 10 + b; }
};

// A default that does not fit T is an error only where a call uses it.
struct NoZero { explicit NoZero(int n); int v; };
NoZero::NoZero(int n) : v(n) {}
template <class T>
struct Lazy {
    int never(T t = T()) { return t.v; }
    int given(int n = 8) { return n; }
};

template <class T, int N>
void all() {
    Store<T, N> s;
    std::printf("%d %d %d\n", s.literal(1), s.literal(1, 2), s.literal(1, 2, 'a', false));
    std::printf("%d %d\n", s.order(), s.order(acquire));
    std::printf("%d %d\n", s.constant(), s.constant(1));
    std::printf("%d %d\n", s.zero(), s.zero(T(2)));
    std::printf("%d %d\n", s.member(), s.member(1, 2));
    std::printf("%d %d %d\n", s.bound(), s.referred(), s.pointer());
    std::printf("%d %d\n", s.floating(), s.braced());
    std::printf("%d\n", s.call());
    std::printf("%d\n", s.call());
    std::printf("%d\n", s.guard());
    std::printf("live %d\n", live);
    std::printf("%d %d\n", s.outside(1), s.closure());
    std::printf("%d %d\n", Store<T, N>::shared(), s.inner(T(1)));
    typename Store<T, N>::Node n;
    std::printf("%d %d\n", n.plus(), n.plus(1));
}

int main() {
    all<int, 3>();
    all<short, 4>();
    all<char, 1>();
    Store<double, 2> d;
    std::printf("%d %d %d\n", d.zero(), d.bound(), d.constant());
    Square<int> q;
    Shape<int> &shape = q;
    std::printf("%d %d\n", shape.area(), q.area());
    Many<int, char, double> three;
    Many<> none;
    std::printf("%d %d %d\n", three.count(), none.count(), none.count(5));
    Lazy<NoZero> lazy;
    NoZero five(5);
    std::printf("%d %d\n", lazy.given(), lazy.never(five));
    std::printf("%d\n", strict_twice(strict));
    return 0;
}
