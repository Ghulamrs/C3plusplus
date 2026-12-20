#include <cstdio>
#include <string>
#include <unordered_map>
#include <map>

struct Slot {
    std::string name;
    int off;
    const char *tag;
    Slot(std::string n = std::string("none"), int o = 7, const char *t = nullptr) : name(n), off(o), tag(t) {}
};

template <class A, class B> struct Duo {
    A k;
    B v;
    Duo(const A &a, const B &b) : k(a), v(b) {}
};

template <class K, class V> struct Table {
    typedef Duo<K, V> value_type;
    int sum;
    int total(const value_type &p) { return p.v.off + p.k + (p.v.tag == nullptr ? 4 : 0); }
    int add(K k) { const int r = total(value_type(k, V())); sum = sum + r; return sum; }
};

int main() {
    std::unordered_map<int, Slot> m;
    m[3].off = 4;
    m[5];
    std::map<int, Slot> o;
    o[2].off += 10;
    Table<int, Slot> t;
    t.sum = 0;
    t.add(1);
    std::printf("%d %d %s %d %d %d\n", m[3].off, m[5].off, m[5].name.c_str(), o[2].off, t.add(2), m[5].tag == nullptr);
    return 0;
}
