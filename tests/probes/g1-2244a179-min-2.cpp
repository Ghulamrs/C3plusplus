#include <cstdio>

namespace opt {
struct Ins { int op; };
struct Entry { Ins pair[2]; };
template <class E> int scan(const E &e) { return first(e.pair); }
int first(const Ins *p) { return p[1].op; }
}

int main() {
    opt::Entry e;
    e.pair[1].op = 7;
    std::printf("%d\n", opt::scan(e));
    return 0;
}
