// R5 (m8r5e85): map:97's `value_type(k, V())` where the pair's destructor is implicit and non-trivial (a key with a destructor).
#include <cstdio>
#include <map>
#include <string>
#include "lifetime.h"

struct Pt {
    int x, y;
    Pt();
};
Pt::Pt() : x(7), y(-1) {}

struct Raw { int a; double b; };     // no constructor: `Raw()` is zeroed

struct Key {
    int n;
    Key(int k);
    Key(const Key &o);
    ~Key();
};
Key::Key(int k) : n(k) { lfBuilt(this, "Key"); }
Key::Key(const Key &o) : n(o.n) { lfBuilt(this, "Key"); }
Key::~Key() { lfGone(this, "Key"); }

template <typename K, typename V> struct Two {
    K first; V second;
    Two(const K &k, const V &v) : first(k), second(v) {}
    Two(const K &k, V &&v) : first(k), second(static_cast<V &&>(v)) {}
};

template <typename K, typename V> struct Shelf {
    typedef Two<K, V> value_type;
    int used;
    V last;
    Shelf() : used(0), last() {}
    int put(const value_type &e) { last = e.second; return used++; }
    V &at(const K &k) { int u = put(value_type(k, V())); used += u; return last; }
};

int main() {
    lfWatch();
    std::map<std::string, Pt> m;
    m["a"].y = 9;
    Pt &q = m["b"];
    std::printf("%d %d %d %d %d\n", m["a"].x, m["a"].y, q.x, q.y, static_cast<int>(m.size()));
    std::map<std::string, Raw> r;
    r["c"].a += 2;
    double rb = r["d"].b;
    std::printf("%d %.1f %d\n", r["c"].a, rb, static_cast<int>(r.size()));
    Shelf<Key, Pt> s;
    s.at(Key(4)).x += 3;
    Shelf<Key, Raw> w;
    w.at(Key(6)).a = 5;
    std::printf("%d %d %d %d %.1f\n", s.used, s.last.x, s.last.y, w.last.a, w.last.b);
    return 0;
}
