#include <cstdio>
#include <vector>

int lv = 0, clv = 0, rv = 0, copies = 0, dtors = 0;
struct Key {
    int v;
    Key(int x = 0) : v(x) {}
    Key(const Key &o) : v(o.v) { ++copies; }
    ~Key() { ++dtors; }
};
int operator<(Key &a, const Key &b) { ++lv; return a.v < b.v; }
int operator<(const Key &a, const Key &b) { ++clv; return a.v < b.v; }
int operator<(Key &&a, const Key &b) { ++rv; return a.v < b.v; }
Key operator+(const Key &a, const Key &b) { return Key(a.v + b.v); }
struct Item { Key name; int n; Item() : n(0) {} };
struct Res { Key key; };
Res resOf(const Item &i) { Res r; r.key.v = i.n * 2; return r; }
Res &same(Res &r) { return r; }

template <class T> struct Bag {
    std::vector<T> v;
    T operator[](std::size_t k) const { return v[k]; }
    std::size_t size() const { return v.size(); }
};

template <class T> struct Index {
    int temp(const Bag<T> &v) const {
        const Key want(2);
        int k = 0;
        for (std::size_t i = 0; i < v.size(); ++i) if (v[i].name < want) k += v[i].n;
        return k;
    }
    int call(const std::vector<T> &v) const {
        const Key want(2);
        int k = 0;
        for (std::size_t i = 0; i < v.size(); ++i) { if (resOf(v[i]).key < want) k += v[i].n; }
        return k;
    }
    int lval(const std::vector<T> &v, Res &r) const {
        int k = 0;
        for (std::size_t i = 0; i < v.size(); ++i) { if (same(r).key < v[i].name) k += v[i].n; }
        return k;
    }
    int sum(const std::vector<T> &v) const {
        int k = 0;
        for (std::size_t i = 0; i < v.size(); ++i) k += (v[i].name + v[0].name).v + (v[i].name + 5).v + (7 + v[i].name).v;
        return k;
    }
};

int main() {
    {
        Bag<Item> b;
        b.v.resize(4);
        for (int i = 0; i < 4; ++i) { b.v[i].name.v = i; b.v[i].n = i + 1; }
        copies = dtors = 0;
        Index<Item> x;
        Res r; r.key.v = 1;
        int a = x.temp(b); std::printf("%d lv=%d clv=%d rv=%d c=%d d=%d\n", a, lv, clv, rv, copies, dtors);
        a = x.call(b.v); std::printf("%d lv=%d clv=%d rv=%d c=%d d=%d\n", a, lv, clv, rv, copies, dtors);
        a = x.lval(b.v, r); std::printf("%d lv=%d clv=%d rv=%d c=%d d=%d\n", a, lv, clv, rv, copies, dtors);
        a = x.sum(b.v); std::printf("%d lv=%d clv=%d rv=%d c=%d d=%d\n", a, lv, clv, rv, copies, dtors);
    }
    std::printf("c=%d d=%d\n", copies, dtors);
    return 0;
}
