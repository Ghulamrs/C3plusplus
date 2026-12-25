// A trailing return type after a parameter list that ends in a function parameter pack: `auto call(F f, A &&... a) -> int`.
#include <cstdio>
#include <utility>

static int add(int a, int b) { return a + b; }
static int length(const char *s) { int n = 0; while (s[n]) n++; return n; }
struct Mul {
    int k;
    int operator()(int x) const { return x * k; }
};

template <class F, class... A>
auto call(F f, A &&... a) -> int { return f(std::forward<A>(a)...); }

template <class R, class... A>
auto count(A... a) -> R { return R(sizeof...(a)) + R(sizeof...(A)); }

template <class T, class... Rest>
auto firstOf(T t, const Rest &... rest) -> decltype(t + t) { return t + t + static_cast<T>(sizeof...(rest)); }

struct Caller {
    int calls;
    template <class F, class... A> auto operator()(F f, A... a) -> int { ++calls; return f(a...); }
};

int main() {
    Mul m = { 3 };
    int v = 4;
    std::printf("%d %d %d\n", call(add, 1, v), call(length, "four"), call(m, v));
    std::printf("%d %.1f\n", count<int>(1, 2.5, 'c'), count<double>());
    std::printf("%d %.1f\n", firstOf(3, 'a', "b"), firstOf(1.5));
    Caller c = { 0 };
    const int sum = c(add, 2, 3) + c(m, 5);
    std::printf("%d %d\n", sum, c.calls);
    return 0;
}
