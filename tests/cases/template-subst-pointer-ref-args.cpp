#include <cstdio>
#include <functional>
#include <string>
#include <utility>

struct K { int v; };

int size(const std::string &s) { return (int)s.size(); }
void grow(K &k, int n) { k.v += n; }
int twice(const K &k) { return 2 * k.v; }

template <class... A> struct Held {
    int (*call_)(A...);
    int operator()(A... a) const { return call_(std::forward<A>(a)...); }
};

template <class F, class... A> void through(void *p, A &&...a) { (*static_cast<F *>(p))(std::forward<A>(a)...); }

int main() {
    K k = {3};
    std::string s("four");
    Held<const K &> h = {twice};
    void (*g)(K &, int) = grow;
    through<void (*)(K &, int)>(&g, k, 5);
    std::function<int(const std::string &)> f = size;
    std::function<void(K &, int)> e = grow;
    e(k, 1);
    std::printf("%d %d %d\n", h(k), f(s), k.v);
    return 0;
}
