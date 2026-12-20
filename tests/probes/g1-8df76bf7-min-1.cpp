#include <cstdio>

namespace opt {
struct Control {
    int tag;
    Control() : tag(0) {}
    Control(const Control &o) : tag(o.tag) {}
    Control &operator=(const Control &o) { tag = o.tag; return *this; }
    Control &operator=(Control &&o) { tag = o.tag + 1000; return *this; }
};
struct Ins { int op; };

template <class E> struct Flow {
    template <class Fn> int scan(const E &e, Fn f) {
        Control d;
        d = constOf(e);
        return d.tag + f(0);
    }
};

const Control constOf(const Ins &i) { Control c; c.tag = i.op; return c; }
}

static int zero(int) { return 0; }

int main() {
    opt::Ins i = { 7 };
    opt::Flow<opt::Ins> f;
    std::printf("%d\n", f.scan(i, zero));
    return 0;
}
