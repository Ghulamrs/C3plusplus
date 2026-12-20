// R5-o: a class over a pack read once per pack length, its members forwarding the pack to a function object through `*p`, to a
// function pointer held in a local, a parameter or a data member, and std::function over a function and a lambda.
#include <cstdio>
#include <functional>
#include <utility>
struct Add { int k; int operator()(int a, double b) const { return a + static_cast<int>(b) + k; } };
int mul(int a, double b) { return a * static_cast<int>(b); }
template <class F, class... A> struct Through {
    static int object(void *p, A... a) { return (*static_cast<F *>(p))(std::forward<A>(a)...); }
    static int pointer(F f, A... a) { return f(a...); }
};
template <class... A> struct Held {
    int (*call_)(A...);
    int operator()(A... a) const { return call_(std::forward<A>(a)...); }
};
int main() {
    Add add = { 3 };
    int (*fp)(int, double) = mul;
    Held<int, double> held = { mul };
    std::function<int(int, double)> f = mul;
    const int k = 4;
    std::function<int(int)> g = [k](int x) { return x * k; };
    std::printf("%d %d %d %d %d %d\n", Through<Add, int, double>::object(&add, 4, 5.5), Through<int (*)(int, double), int, double>::object(&fp, 6, 2.0),
                Through<int (*)(int, double), int, double>::pointer(mul, 3, 3.0), held(7, 2.0), f(2, 8.0), g(5));
    return 0;
}
