#include <cstdio>

struct Id {
    Id() : n_(0) {}
    explicit Id(unsigned long long n) : n_(n) {}
    unsigned long long n_;
};

template <class T> struct Slot {
    Id id_;
    T held_;
    void set(const T &v, unsigned long long n) {
        held_ = v;
        id_ = Id(n);
    }
    void clear() { id_ = Id(); }
};

int main() {
    Slot<int> a;
    a.set(4, 9);
    Slot<char> b;
    b.set('x', 2);
    const unsigned long long before = a.id_.n_ + b.id_.n_;
    b.clear();
    std::printf("%llu %llu %d\n", before, a.id_.n_ + b.id_.n_, a.held_);
    return 0;
}
