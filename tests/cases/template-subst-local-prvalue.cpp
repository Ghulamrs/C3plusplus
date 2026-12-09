// R5 (m8r5e65): `T x = o.f()`, a local initialised by a call's prvalue of its own trivially copied class - __tree's insertAll.
#include <cstdio>
#include <map>
#include <set>
#include <string>

struct Cursor { const int *at; int step; };

template <typename T> struct Ring {
    T v[4];
    Cursor first() const { Cursor c = { &v[0], 1 }; return c; }
    T sum(const Ring &o) const {
        T s = T();
        Cursor c = o.first();
        for (int k = 0; k < 4; k++, c.at += c.step) s += *c.at + v[k];
        return s;
    }
};

struct Key {     // m8r5e67: C6xPipe's Form, a map copied (insertAll) and then compared (__tree_equal)
    int kind; std::string name;
    bool operator<(const Key &o) const { return kind != o.kind ? kind < o.kind : name < o.name; }
    bool operator==(const Key &o) const { return kind == o.kind && name == o.name; }
};
typedef std::map<Key, long> Form;

int main() {
    Form f;
    Key k1 = { 1, "a" }, k2 = { 2, "b" };
    f[k1] = 3; f[k2] = 4;
    Form g = f;
    std::printf("%d", g == f ? 1 : 0);
    g[k1] = 5;
    std::printf(" %d\n", g == f ? 1 : 0);
    std::set<int> a;
    for (int i = 0; i < 7; i++) a.insert((i * 5) % 11);
    std::set<int> b(a);
    for (std::set<int>::const_iterator i = b.begin(); i != b.end(); ++i) std::printf(" %d", *i);
    std::printf("\n");
    std::map<int, double> m;
    for (int i = 0; i < 5; i++) m[i * 3] = i * 0.5;
    std::map<int, double> n(m);
    for (std::map<int, double>::const_iterator i = n.begin(); i != n.end(); ++i) std::printf(" %d=%.1f", i->first, i->second);
    std::printf("\n");
    Ring<int> r = { { 1, 2, 3, 4 } }, q = { { 10, 20, 30, 40 } };
    std::printf("%d %d\n", r.sum(q), q.sum(r));
    return 0;
}
