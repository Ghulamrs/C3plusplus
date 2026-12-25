// [temp.inst]/13: a default argument is read with the parameters of the templates around it bound as the callee's specialization
// has them - a function template's, a class template's member's and constructor's, a member template's.
#include <cstdio>

struct Less { bool operator()(int a, int b) const { return a < b; } };
struct More { bool operator()(int a, int b) const { return b < a; } };

template <class T, class C>
T best(T a, T b, C c = C()) { return c(a, b) ? b : a; }

template <class T>
T clampTo(T v, T lo = T(), T hi = T(10)) { return v < lo ? lo : hi < v ? hi : v; }

template <class T, int N>
int spread(const T (&)[N], int step = N * 2) { return step + static_cast<int>(sizeof(T)); }

template <class T>
class Counter {
    T start_, now_;
public:
    explicit Counter(T start = T(3)) : start_(start), now_(start) {}
    T advance(T by = T(1)) { now_ += by; return now_; }
    T reset(T to = T()) { now_ = to; return start_; }
    T now() const { return now_; }
    static T twice(T v = T(21)) { return v + v; }
    template <class U> U as(U extra = U(5), T more = T(2)) const { return static_cast<U>(now_) + extra + static_cast<U>(more); }
    struct Mark {
        T at;
        T past(T by = T(7)) const { return at + by; }
    };
};

template <class T>
T run(T v) {
    Counter<T> c;
    c.advance();
    c.advance(v);
    return c.now() + clampTo(v) + best<T, More>(v, T(1)) + Counter<T>::twice();
}

int main() {
    std::printf("%d %d\n", best<int, Less>(3, 4), best<int, More>(3, 4));
    std::printf("%d %d %d\n", clampTo(12), clampTo(-4), clampTo(5, 7));
    std::printf("%.1f\n", clampTo(12.5));
    int a[3] = { 1, 2, 3 };
    std::printf("%d %d\n", spread(a), spread(a, 1));
    Counter<int> c;
    const int one = c.advance(), five = c.advance(4), start = c.reset();
    std::printf("%d %d %d\n", one, five, start);
    std::printf("%d %d\n", c.now(), Counter<int>::twice());
    std::printf("%.1f %d %d\n", c.as<double>(), c.as(1), c.as(1, 1));
    Counter<int>::Mark m = { 2 };
    std::printf("%d %d\n", m.past(), m.past(1));
    std::printf("%d %.1f\n", run(2), run(2.5));
    return 0;
}
