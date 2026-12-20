// A class member passed by reference to a function template's call, `std::swap(h_, o.h_)`, as __hash_table's swap.
#include <cstdio>
#include <string>
#include <unordered_map>
#include <utility>

struct Seed {
    int a, b;
};
template <class T, class H> struct Table {
    T n_;
    H h_;
    Table(T n, int a, int b) : n_(n) { h_.a = a, h_.b = b; }
    void swap(Table &o) {
        std::swap(n_, o.n_);
        std::swap(h_, o.h_);
    }
};

int main() {
    Table<int, Seed> x(1, 2, 3), y(4, 5, 6);
    x.swap(y);
    Table<long long, Seed> u(7, 8, 9), v(10, 11, 12);
    u.swap(v);
    std::unordered_map<std::string, int> a, b;
    a["k"] = 2;
    b["m"] = 4;
    b["n"] = 5;
    a.swap(b);
    std::printf("%d %d %d %lld %d %d %d %d\n", x.n_, x.h_.a, y.h_.b, u.n_, v.h_.a, static_cast<int>(a.size()), a["n"], b["k"]);
    return 0;
}
