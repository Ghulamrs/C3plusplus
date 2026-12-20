#include <unordered_map>
#include <string>
#include <cstdio>

struct Seed { int a; int b; };

template <class T, class H> class Table {
public:
    Table(int n, H h) : n_(n), h_(h) {}
    Table(const Table &o) : n_(o.n_ + 1), h_(o.h_) {}
    Table(Table *o, int k) : n_(k), h_(o->h_) {}
    int key() const { return h_.a * 10 + h_.b + n_; }
private:
    int n_;
    H h_;
};

int main() {
    Seed s = { 3, 4 };
    Table<int, Seed> t(1, s);
    Table<int, Seed> u(t);
    Table<int, Seed> v(&u, 5);
    std::unordered_map<std::string, int> a;
    a["x"] = 1;
    a["y"] = 2;
    std::unordered_map<std::string, int> b(a);
    std::unordered_map<std::string, int> c(std::move(b));
    std::printf("%d %d %d %d %d\n", t.key(), u.key(), v.key(), c["x"] + c["y"], static_cast<int>(c.size()));
}
