#include <cstdio>
#include <vector>

int constEq = 0, mutEq = 0, lv = 0, clv = 0, rv = 0;
struct Key {
    int v;
    Key(int x = 0) : v(x) {}
    bool operator==(const Key &o) const { ++constEq; return v == o.v; }
    bool operator==(const Key &o) { ++mutEq; return v == o.v; }
};
int operator<(Key &a, const Key &b) { ++lv; return a.v < b.v; }
int operator<(const Key &a, const Key &b) { ++clv; return a.v < b.v; }
int operator<(Key &&a, const Key &b) { ++rv; return a.v < b.v; }
struct Item { Key name; mutable Key mname; int n; };

template <class T> struct Index {
    int c(const std::vector<T> &v) const {
        const Key want(2);
        int k = 0;
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (v[i].name == want) k += v[i].n;
            if (v[i].mname == want) k += 10;
            if (v[i].name < want) k += 100;
            if (v[i].mname < want) k += 1000;
            if ((v[i].name) == v[0].mname) k += 10000;
        }
        return k;
    }
    int m(std::vector<T> &v) const {
        Key want(2);
        int k = 0;
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (v[i].name == want) k += v[i].n;
            if (v[i].name < want) k += 100;
            if (want == v[i].name) k += 1000;
            if (v[i].name == 3) k += 10000;
        }
        return k;
    }
};

int main() {
    std::vector<Item> v(4);
    for (int i = 0; i < 4; ++i) { v[i].name = Key(i); v[i].mname = Key(3 - i); v[i].n = i + 1; }
    Index<Item> x;
    int a = x.c(v);
    std::printf("%d ce=%d me=%d lv=%d clv=%d rv=%d\n", a, constEq, mutEq, lv, clv, rv);
    int b = x.m(v);
    std::printf("%d ce=%d me=%d lv=%d clv=%d rv=%d\n", b, constEq, mutEq, lv, clv, rv);
    return 0;
}
