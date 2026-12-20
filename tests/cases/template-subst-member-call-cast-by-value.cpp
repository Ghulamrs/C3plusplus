// A member call on a bound class over a class temporary passed by value, `t_.take(Wide(at))`: the temporary is copied
// into the parameter by the class's copy constructor, or moved by its move constructor, as outside a template.
#include <cstdio>

struct It {
    int p;
    It(int x = 0) : p(x) {}
};

struct Copied {
    int p;
    Copied(const It &i) : p(i.p + 200) {}
    Copied(const Copied &o) : p(o.p + 10) {}
};

struct Moved {
    int p;
    Moved(const It &i) : p(i.p + 300) {}
    Moved(const Moved &o) : p(o.p + 10) {}
    Moved(Moved &&o) : p(o.p + 1000) {}
};

template <class K> struct Tab {
    K base;
    int copied(Copied at) { return at.p + base; }
    int moved(Moved at) { return at.p + base; }
};

template <class K> struct Map {
    Tab<K> t_;
    int copied(It at) { return t_.copied(Copied(at)); }
    int moved(It at) { return t_.moved(Moved(at)); }
};

int main() {
    Map<int> m;
    m.t_.base = 1;
    It j(7);
    std::printf("%d %d\n", m.copied(j), m.moved(j));
    return 0;
}
