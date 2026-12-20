#include <cstdio>
#include <functional>
#include <utility>

struct K { int v; };

struct Bump { int operator()(K &k) const { return ++k.v; } };
struct Read { int operator()(const K &k, int n) const { return k.v * n; } };

template <class F, class... A> int relay(const F &f, A &&...a) { return f(std::forward<A>(a)...); }

int main() {
    K k = {4};
    const K c = {5};
    int d = relay(Bump(), k);
    int e = relay(Read(), c, 2);
    std::function<void(K &)> g = [](K &x) { x.v += 10; };
    std::function<int(const K &)> h = [](const K &x) { return x.v + 1; };
    g(k);
    std::printf("%d %d %d %d\n", d, e, k.v, h(k));
    return 0;
}
