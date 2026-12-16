#include <cstdio>
template <class T> struct Acc {
    T sum = 0;
    template <class F> void add(F f, T v) {
        struct Pair { double in; int times; };
        Pair p;
        p.in = v;
        p.times = f(3);
        Pair *q = &p;
        sum += q->in * p.times;
    }
};
int main() {
    Acc<int> a;
    a.add([](int x) { return x * 2; }, 5);
    a.add([](int x) { return x + 1; }, 2);
    Acc<double> d;
    d.add([](int x) { return x; }, 0.5);
    std::printf("%d %g\n", a.sum, d.sum);
}
