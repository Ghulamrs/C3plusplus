// R5 (m8r5e83): a member type's constructor binding a value-initialised class `V()` by its `V &&` - map:97's `value_type(k, V())`.
#include <cstdio>
#include <map>
#include <unordered_map>
#include "lifetime.h"

struct Pt {
    int x, y;
    Pt();
};
Pt::Pt() : x(7), y(-1) {}

struct Raw { int a; double b; };     // no constructor: `Raw()` is zeroed

struct Log {
    int n;
    Log(int k);
    ~Log();
};
Log::Log(int k) : n(k) { lfBuilt(this, "Log"); }
Log::~Log() { lfGone(this, "Log"); }

template <typename K, typename V> struct Two {
    K first; V second;
    Two() : first(), second() {}
    Two(const K &k, const V &v) : first(k), second(v) {}
    Two(const K &k, V &&v) : first(k), second(static_cast<V &&>(v)) {}
};

template <typename V> struct Shelf {
    typedef Two<int, V> value_type;
    value_type held;
    int used;
    Shelf() : held(), used(0) {}
    int put(const value_type &e) { held = e; return used++; }
    V &at(int k) { Log l(k); put(value_type(k, V())); return held.second; }
};

int main() {
    lfWatch();
    std::map<int, Pt> m;
    m[3].y = 9;
    Pt &q = m[5];
    std::printf("%d %d %d %d %d\n", m[3].x, m[3].y, q.x, q.y, static_cast<int>(m.size()));
    std::unordered_map<int, Raw> r;
    r[1].a += 2;
    double rb = r[2].b;
    std::printf("%d %.1f %d\n", r[1].a, rb, static_cast<int>(r.size()));
    Shelf<Pt> s;
    s.at(4).x += 3;
    Shelf<Raw> w;
    w.at(6).a = 5;
    std::printf("%d %d %d %d %.1f %d\n", s.held.first, s.held.second.x, s.held.second.y, w.held.second.a, w.held.second.b, w.used);
    return 0;
}
