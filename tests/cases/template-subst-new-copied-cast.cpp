#include <cstdio>
#include <type_traits>
#include <utility>

struct Body {
    virtual ~Body() {}
    virtual int run() = 0;
};

template <class F> struct Call : Body {
    F f;
    explicit Call(F &&g) : f(std::move(g)) {}
    int run() { return f(); }
};

struct Task {
    Body *b;
    int tag;
    template <class F> explicit Task(F &&f) : b(0), tag(0) {
        typedef typename std::decay<F>::type Fn;
        b = new Call<Fn>(Fn(std::forward<F>(f)));
        tag = 1;
    }
    ~Task() { delete b; }
};

struct Seven {
    int k;
    int operator()() { return k; }
};

int main() {
    Seven s = { 7 };
    Task a(s);
    Seven t = { 9 };
    Task c(static_cast<Seven &&>(t));
    std::printf("%d %d %d\n", a.b->run(), c.b->run(), a.tag + c.tag);
    return 0;
}
