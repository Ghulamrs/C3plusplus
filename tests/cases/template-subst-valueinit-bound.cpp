// R5 (m8r5e81): a member type's constructor binding a value-initialised class `V()` by its `const V &` - map:97's `value_type(k, V())`.
#include <cstdio>
#include <map>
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
};

template <typename V> struct Shelf {
    typedef Two<int, V> value_type;
    value_type slot[4];
    int used;
    Shelf() : slot(), used(0) {}
    int put(const value_type &e) { slot[used] = e; return used++; }
    V &at(int k) { Log l(k); int i = put(value_type(k, V())); return slot[i].second; }
};

int main() {
    lfWatch();
    std::map<int, Pt> m;
    m[3].y = 9;
    Pt &q = m[5];
    std::printf("%d %d %d %d %d\n", m[3].x, m[3].y, q.x, q.y, static_cast<int>(m.size()));
    std::map<int, Raw> r;
    r[1].a += 2;
    double rb = r[2].b;
    std::printf("%d %.1f %d\n", r[1].a, rb, static_cast<int>(r.size()));
    Shelf<Pt> s;
    s.at(4).x += 3;
    Shelf<Raw> w;
    w.at(6).a = 5;
    std::printf("%d %d %d %d %.1f %d\n", s.slot[0].first, s.slot[0].second.x, s.slot[0].second.y, w.slot[0].second.a, w.slot[0].second.b, w.used);
    return 0;
}
