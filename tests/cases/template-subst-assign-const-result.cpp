// A call's class result assigned to an object: an rvalue its move assignment takes, unless the result is const, which
// binds no `C &&` and takes the copy assignment ([dcl.init.ref]/5) - under a binding as outside one.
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
    int held(const E &e) {
        Control d;
        d = constOf(e);
        return d.tag;
    }
    int moved(const E &e) {
        Control d;
        d = plainOf(e);
        return d.tag;
    }
};

const Control constOf(const Ins &i) { Control c; c.tag = i.op; return c; }
Control plainOf(const Ins &i) { Control c; c.tag = i.op; return c; }
}

int main() {
    opt::Ins i = { 7 };
    opt::Flow<opt::Ins> f;
    std::printf("%d %d\n", f.held(i), f.moved(i));
    return 0;
}
