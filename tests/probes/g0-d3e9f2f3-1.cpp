#include <cstdio>
#include <map>
#include <string>
#include <vector>
struct Key { std::string name; int weight; };
struct Fix { int v; long long big() const { return (1LL << 40) + v; } unsigned char uc() const { return 250; } const int &ref() const { return v; } int *ptr() { return &v; } double d(int k) const { return k * 0.5; } bool flag() const { return v > 2; } Key key() const { Key k = {"kk", v}; return k; } const char *str() const { return "str"; } };
template <class E> struct Tally {
    E n;
    Tally() : n(0) {}
    void add(int v) { n += v; }
    template <class K> void look(const std::map<std::string, int> &at, K key) { const auto pad = at.find(key); if (pad != at.end()) n += pad->second; }
    template <class K> void bump(std::map<std::string, int> &at, K key) { auto pad = at.find(key); if (pad != at.end()) pad->second += 10; auto end = at.end(); auto sz = at.size(); n += pad == end ? 1 : (int)sz; }
    template <class K> void fix(Fix &f, K k) {
        auto a = f.big(); auto b = f.uc(); auto c = f.ref(); auto p = f.ptr(); auto d = f.d(3); auto g = f.flag(); const auto s = f.str(); auto key = f.key();
        c += 100; *p += 1; b += 10; a += k;
        n += (E)(a >> 38) + b + c + (E)(d * 2) + g + s[1] + (E)key.name.size() + key.weight + (E)sizeof(a) + (E)sizeof(b) * 10 + (E)sizeof(d) * 100;
    }
    template <class K> void refs(Fix &f, K k) { auto &r = f.ref(); const auto &cr = f.big(); auto *q = f.ptr(); auto &&u = f.d(k); *q += 2; n += r + (E)(cr >> 40) + (E)u; }
    template <class K> void vec(std::vector<K> &v, K k) { auto it = v.begin(); auto e = v.end(); auto n0 = v.size(); auto first = v.front(); auto &last = v.back(); last = k; n += (E)(e - it) + (E)n0 + (E)first + (E)*it; }
    template <class K> void shadow(Fix &f, K k) { auto pad = f.big(); { auto pad = f.uc(); n += pad; } { auto pad = f.d(k); n += (E)pad; } n += (E)(pad >> 40); }
};
int main() {
    std::map<std::string, int> at; at["a"] = 5; at["c"] = 7;
    Tally<int> t; Tally<double> d;
    t.bump(at, std::string("c")); t.bump(at, std::string("d")); t.look(at, std::string("a")); t.look(at, "c"); d.look(at, std::string("c")); d.bump(at, "a");
    Fix f = {3};
    t.fix(f, 1); d.fix(f, 2LL); t.refs(f, 4); d.refs(f, 6);
    std::vector<int> vi(3, 4); std::vector<double> vd(2, 1.5);
    t.vec(vi, 9); d.vec(vd, 2.5); t.shadow(f, 5); d.shadow(f, 7);
    printf("%d %g %d %d %d %g\n", t.n, d.n, at["c"], f.v, vi[2], vd[1]);
    return 0;
}
