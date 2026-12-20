#include <cstdio>
#include <functional>
#include <string>

static int live = 0;
struct Tracked {
    int v;
    explicit Tracked(int x) : v(x) { live++; }
    Tracked(const Tracked &o) : v(o.v) { live++; }
    ~Tracked() { live--; }
};

int size(std::string t) { return (int)t.size(); }
int both(std::string s, const std::string &t) { return (int)(s.size() + t.size()); }
int value(Tracked t) { return t.v; }

template <class... A> struct Held {
    int (*call_)(A...);
    int operator()(A... a) const { return call_(a...); }
};

template <class... A> int count(A... a) { return (int)sizeof...(a); }

int main() {
    std::string s("abc");
    Held<std::string> h = {size};
    Held<std::string, const std::string &> h2 = {both};
    Held<Tracked> h3 = {value};
    std::function<int(std::string)> f = size;
    std::function<int(std::string, const std::string &)> g = both;
    {
        Tracked t(9);
        std::printf("%d %d %d %d %d %d\n", h(s), h2(s, s), h3(t), f(s), g(s, s), count(s, t, s));
    }
    std::printf("%d\n", live);
    return 0;
}
