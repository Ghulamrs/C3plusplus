// A class template's default member initialiser casts to its own parameter: `T t = T(kEq);` is read for each constructor that leaves
// the member out with T as the specialization has it, a nested class's and an aggregate's too.
#include <stdio.h>
enum { kEq = 1 };
template <class T> struct Box { T t = T(kEq); double d = double(kEq) / 2; };
template <class T, int N> class Meter {
    T low_ = T(N), high_ = low_ + T(N * 2);
    int width_ = N;
public:
    struct Tick { T at = T(4); int n = N; };
    Meter() {}
    explicit Meter(T low) : low_(low) {}
    T span() const { return high_ - low_; }
    T low() const { return low_; }
    int width() const { return width_ + Tick().n; }
    T tick() const { Tick t; return t.at; }
};
int main() {
    Box<long> b;
    printf("%d %.1f\n", static_cast<int>(b.t), b.d);
    Meter<int, 3> m, from(5);
    Meter<double, 2> d;
    printf("%d %d %d %d\n", m.low(), m.span(), from.low(), from.span());
    printf("%.1f %.1f %d %.1f\n", d.low(), d.span(), d.width(), d.tick());
    return 0;
}
