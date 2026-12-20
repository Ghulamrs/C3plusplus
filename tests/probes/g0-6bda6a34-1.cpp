#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <unordered_map>
int copies = 0;
struct Triv { int a; long b; };
struct Cp { int v; Cp(int x) : v(x) {} Cp(const Cp &o) : v(o.v) { copies++; } };
struct Src { Triv t; Triv make(int k) const { Triv r = {k, t.b}; return r; } Cp cp(int k) const { return Cp(k + 1); } const Triv &ref(int) const { return t; } Triv *ptr(int) { return &t; } };
template <class E> struct Tally {
    E n;
    Tally() : n(0) {}
    template <class K> void look(const std::map<std::string, int> &at, K key) {
        const std::map<std::string, int>::const_iterator pad = at.find(key);
        if (pad != at.end()) n += pad->second;
        std::map<std::string, int>::const_iterator lo = at.lower_bound(key), hi = at.upper_bound(key);
        for (; lo != hi; ++lo) n += 1000;
    }
    template <class K> void sets(std::set<K> &s, K key) { typename std::set<K>::iterator it = s.find(key); if (it != s.end()) n += (E)*it; std::pair<typename std::set<K>::iterator, bool> r = s.insert(key); n += r.second ? 100 : 200; }
    template <class K> void um(const std::unordered_map<int, K> &m, int key) { typename std::unordered_map<int, K>::const_iterator it = m.find(key); if (it != m.end()) n += (E)it->second; }
    template <class K> void vec(std::vector<int> &v, K at) { std::vector<int>::iterator it = v.begin() + at; std::vector<int>::iterator e = v.end(); n += *it + (int)(e - it); it = v.erase(it); n += *it; }
    template <class K> void own(Src &s, K k) { Triv a = s.make(k); const Triv b = s.make(k + 1); Triv c = s.ref(k); Triv *d = s.ptr(k); Cp e = s.cp(k); a.a += 1; n += a.a + b.a * 10 + c.b * 100 + d->b * 1000 + e.v * 10000; }
};
int main() {
    std::map<std::string, int> at; at["a"] = 5; at["c"] = 7;
    Tally<int> t; Tally<long long> l;
    t.look(at, std::string("a")); t.look(at, std::string("b")); t.look(at, "c"); l.look(at, std::string("c"));
    std::set<int> si; si.insert(3); std::set<char> sc;
    t.sets(si, 3); t.sets(si, 4); l.sets(sc, 'x');
    std::unordered_map<int, double> um; um[2] = 2.5; std::unordered_map<int, short> us; us[1] = 7;
    t.um(um, 2); t.um(um, 3); l.um(us, 1);
    std::vector<int> v; for (int i = 0; i < 5; i++) v.push_back(i * 3);
    t.vec(v, 1); l.vec(v, 2L);
    Src s = {{1, 2}};
    t.own(s, 3); l.own(s, (short)4);
    printf("%d %lld %d %d\n", t.n, l.n, (int)v.size(), copies >= 0);
    return 0;
}
