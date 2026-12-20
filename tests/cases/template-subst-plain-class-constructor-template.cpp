#include <cstdio>

struct Tag {
    Tag() : n_(3) {}
    int n_;
};

struct Five {
    int get() const { return 5; }
};

template <class T> int twice(const T &t) { return 2 * t.get(); }

struct Meter {
    int v_;
    Tag t_;
    template <class T> explicit Meter(const T &t) : v_(twice(t)), t_() { v_ += t_.n_; }
    template <class T> int more(const T &t) { return v_ + twice(t); }
};

int main() {
    Meter m((Five()));
    std::printf("%d %d %d\n", m.v_, m.t_.n_, m.more(Five()));
    return 0;
}
