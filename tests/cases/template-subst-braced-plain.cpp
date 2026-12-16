#include <cstdio>
#include <vector>

struct Span { int from; int to; };
struct P { int a; double b; };

template <class T> int pick(T t) {
    P p = P{t, 2.5};
    return p.a + static_cast<int>(p.b * 2);
}

template <class E> struct Spans {
    int n = 0;
    template <class F> void build(F f) {
        std::vector<Span> spans;
        spans.push_back(Span{f(1), 2});
        Span t = Span{3, f(4)};
        n += spans[0].from + t.to + static_cast<int>(spans.size());
    }
};

int main() {
    Spans<int> g;
    g.build([](int x) { return x * 10; });
    std::printf("%d %d\n", g.n, pick(3) + pick(7));
}
