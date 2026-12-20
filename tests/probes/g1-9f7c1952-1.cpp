#include <cstdio>
#include <string>
struct Rec { int a; long b; };
struct Res { int a; long b; };
class Typer {
public:
    int bias;
    static int calls;
    int run(const Rec &r) const { return copied(r).a + static_cast<int>(this->copied(r).b) + twice(r.b) + Typer::twice(r.a) + pick(r.a) + pick(r.a, 1); }
    template <class R> static Res copied(const R &r) { ++calls; Res out; out.a = r.a * 2; out.b = r.b + 10; return out; }
    template <class T> static T outOfClass(T v);
    template <class T> static int pick(T v) { return static_cast<int>(v) + 100; }
    template <class T> int pick(T v, int) const { return static_cast<int>(v) + bias; }
    template <class T, class U> static long long two(T a, U b) { return static_cast<long long>(a) * 1000 + static_cast<long long>(b) + sizeof(T) * 10 + sizeof(U); }
    template <class F> static int apply(F f, int x) { return f(x) + calls; }
    template <class T> static std::string name(const T &v, int n = 2) { return std::string(n, static_cast<char>('a' + v)); }
private:
    template <class T> static int twice(T v) { return static_cast<int>(v * 2); }
};
int Typer::calls = 0;
template <class T> T Typer::outOfClass(T v) { ++calls; return v + static_cast<T>(calls); }
static int neg(int x) { return -x; }
int main() {
    Typer t = { 7 };
    Rec r = { 3, 4 };
    Res s = Typer::copied(r);
    Res u = t.copied(s);
    int v1 = t.run(r);
    double v2 = Typer::outOfClass(1.5);
    int v3 = t.outOfClass(2);
    int v4 = 5;
    long long v5 = Typer::two('a', 2.5) + Typer::two<short, long long>(1, 2);
    int v6 = Typer::apply(neg, 5) + Typer::apply([](int x) { return x * 2; }, 4);
    std::string v7 = Typer::name(2) + Typer::name(1LL, 3);
    std::printf("%d %ld %d %ld %d %.1f %d %d %lld %d %s %d\n", s.a, s.b, u.a, u.b, v1, v2, v3, v4, v5, v6, v7.c_str(), Typer::calls);
    return 0;
}
