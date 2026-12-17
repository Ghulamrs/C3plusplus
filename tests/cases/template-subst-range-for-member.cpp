#include <cstdio>
#include <vector>

struct Summer {
    int base;
    template <class R> int sum(const R &r) const {
        int s = base;
        for (const int &x : r.values) s += x;
        return s;
    }
};

template <class R> int count(const R *r) {
    int n = 0;
    for (const int &x : r->values) n += x > 2;
    return n;
}

struct Bag {
    std::vector<int> values;
};

int main() {
    Bag b;
    b.values.push_back(2);
    b.values.push_back(3);
    b.values.push_back(4);
    Summer s;
    s.base = 1;
    std::printf("%d %d\n", s.sum(b), count(&b));
    return 0;
}
