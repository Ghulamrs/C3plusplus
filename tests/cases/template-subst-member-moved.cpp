#include <cstdio>
#include <utility>
struct Body { virtual ~Body() {} virtual void run() = 0; };
template <class F> struct Call : Body {
    F f;
    explicit Call(F &&g) : f(std::move(g)) {}
    void run() { f(); }
};
template <class F> Body *wrap(F &&f) { return new Call<F>(std::move(f)); }
int main() {
    int n = 3, k = 0;
    Body *b = wrap([&k, n] { k += n * 2; });
    b->run();
    delete b;
    std::printf("%d\n", k);
}
