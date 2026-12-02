// R5-c step 12: `f(t)` with a type-dependent argument naming the class's own member ([temp.dep.candidate]): the
// member found at the definition hides the namespace's function and ADL adds nothing ([basic.lookup.argdep]/3).
#include <stdio.h>

namespace ns {
struct Tag { int v; };
int show(Tag t) { return 1000 + t.v; }
}

int twice(int x) { return 2 * x; }

struct Base {
    int bump(int x) { return x + 1; }
};

template <typename T>
struct Box : Base {
    T v;
    Box(T x);
    int pick(int x) { return x * 10; }
    int pick(double x) { return static_cast<int>(x) * 100; }
    int peek(T x) const { return static_cast<int>(x) + 3; }
    int peek(T x) { return static_cast<int>(x) + 5; }
    int twice(T x) { return static_cast<int>(x) * 4; }
    int run(T t) { return pick(t) + twice(t) + bump(t) + peek(t); }
    int crun(T t) const { return peek(t); }
};

template <typename T>
Box<T>::Box(T x) : v(x) {}

template <typename T>
struct Holder {
    int show(T t) { return t.v + 7; }
    int call(T t) { return show(t); }
};

int main() {
    Box<int> a(2);
    Box<double> b(3.5);
    const Box<int> c(4);
    printf("%d %d\n", a.run(1), b.run(2.0));
    printf("%d %d\n", c.crun(6), a.crun(6));
    Holder<ns::Tag> h;
    ns::Tag g = { 9 };
    printf("%d %d %d\n", h.call(g), ns::show(g), twice(3));
    return 0;
}
