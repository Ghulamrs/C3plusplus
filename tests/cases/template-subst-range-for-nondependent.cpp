// A range-based for over a range no binding changes, in a member of a class template the read makes: its begin and end, and a
// class iterator's !=, * and ++, are the read's, and each is defined.
#include <cstdio>
#include <map>
#include <string>
#include <vector>

struct Ring {
    int v[3];
    struct It {
        const int *p;
        bool operator!=(const It &o) const { return p != o.p; }
        const int &operator*() const { return *p; }
        It &operator++() { ++p; return *this; }
    };
    It begin() const { It i = { v }; return i; }
    It end() const { It i = { v + 3 }; return i; }
};

template <class E> struct Tally {
    std::vector<int> v;
    std::map<int, std::string> m;
    Ring r;
    E scale;
    E sum() const {
        E s = 0;
        for (int x : v) s += x * scale;
        for (int x : r) s += x;
        return s;
    }
    int names() const {
        int n = 0;
        for (const std::pair<const int, std::string> &e : m) n += e.first * static_cast<int>(e.second.size());
        return n;
    }
};

int main() {
    Tally<long> t;
    t.v.push_back(3);
    t.v.push_back(4);
    t.r.v[0] = 1, t.r.v[1] = 10, t.r.v[2] = 100;
    t.scale = 2;
    t.m[2] = "ab";
    t.m[5] = "xyz";
    Tally<double> d;
    d.v.push_back(1);
    d.r.v[0] = d.r.v[1] = d.r.v[2] = 0;
    d.scale = 0.5;
    std::printf("%ld %d %.1f %d\n", t.sum(), t.names(), d.sum(), d.names());
}
