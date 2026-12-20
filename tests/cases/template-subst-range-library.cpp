#include <cstdio>
#include <vector>

struct Span { int from, to; };

template <class T> struct Widths {
    T n;
    Widths() : n(0) {}
    void add(const std::vector<Span> &spans, T k) {
        for (const Span &s : spans) n += (s.to - s.from) * k;
    }
};

template <class A, class F> int applied(A a, F f) { return f(*a); }

template <class T> T scaled(const std::vector<int> &v, T k) {
    T n = 0;
    for (int x : v) n += x * k;
    return n;
}

int twice(int x) { return 2 * x; }

int main() {
    Widths<int> wi;
    Widths<double> wd;
    std::vector<Span> spans;
    Span a = {1, 4}, b = {2, 7};
    spans.push_back(a);
    spans.push_back(b);
    wi.add(spans, 2);
    wd.add(spans, 0.5);
    std::vector<int> v;
    v.push_back(1);
    v.push_back(2);
    v.push_back(4);
    int one = 5;
    std::printf("%d %g %d %g %d\n", wi.n, wd.n, scaled(v, 3), scaled(v, 0.5), applied(&one, twice));
}
