// [basic.lookup.argdep]/2: a member class's associated namespace is the innermost one around its outermost class, so a
// friend defined in n::C::In, and n's own functions over it, are found by an argument of that class.
#include <cstdio>

namespace n {
class C {
    int v;
public:
    C(int x) : v(x) {}
    class In {
        int w;
    public:
        In(int x) : w(x) {}
        friend int inner(const In &i) { return i.w; }
        struct Deep { int d; };
    };
    friend int look(const C &c) { return c.v; }
};
int plain(const C::In &i) { return inner(i) * 2; }
int deepest(const C::In::Deep &d) { return d.d * 3; }
template <class T> struct Box { struct Cell { T t; }; };
int cell(const Box<int>::Cell &c) { return c.t + 4; }
}

int main() {
    n::C c(9);
    n::C::In i(2);
    n::C::In::Deep d;
    d.d = 5;
    n::Box<int>::Cell b;
    b.t = 6;
    std::printf("%d %d %d %d %d\n", look(c), inner(i), plain(i), deepest(d), cell(b));
    return 0;
}
