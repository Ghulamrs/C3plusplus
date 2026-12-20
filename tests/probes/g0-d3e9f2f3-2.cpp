#include <cstdio>
#include <map>
#include <string>
static bool has(const std::map<std::string, int> &m, const std::string &k) { return m.find(k) != m.end() && m.find(k)->second > 0; }
static int cnt(const std::map<int, long long> &m) { return (int)m.size(); }
struct Fix { int v; long long big() const { return (1LL << 40) + v; } unsigned char uc() const { return 250; } double half() const { return v * 0.5; } bool flag() const { return v > 2; } const char *str() const { return "str"; } int *ptr() { return &v; } };
template <class E> struct Tally {
    int n = 0;
    template <class K> void look(const std::map<std::string, int> &at, K key) { const auto pad = at.find(key); if (pad != at.end()) n += pad->second; }
    template <class K> void bump(std::map<std::string, int> &at, K key) { auto pad = at.find(key); if (pad != at.end()) pad->second += 10; }
    template <class K> void wide(const std::map<int, long long> &m, K key) { const auto it = m.find(key); if (it != m.end()) { auto v = it->second; v >>= 30; n += v; } }
    template <class K> void big(const Fix &f, K k) { const auto a = f.big(); n += a >> 38; n += k; }
    template <class K> void uc(const Fix &f, K k) { auto b = f.uc(); b += 10; n += b; n += k; }
    template <class K> void half(const Fix &f, K k) { const auto d = f.half(); n += d * 4; n += k; }
    template <class K> void flag(const Fix &f, K k) { auto g = f.flag(); if (g) n += k; }
    template <class K> void str(const Fix &f, K k) { const auto s = f.str(); n += s[1]; n += k; }
    template <class K> void ptr(Fix &f, K k) { auto p = f.ptr(); *p += k; n += *p; }
    template <class K> void two(const std::map<std::string, int> &at, K key) { const auto a = at.find(key); const auto e = at.end(); if (a != e) n += a->second * 2; }
    template <class K> void shadow(const Fix &f, K k) { auto pad = f.big(); { auto pad = f.uc(); n += pad; } n += pad >> 40; n += k; }
};
int main() {
    std::map<std::string, int> at; at["a"] = 5; at["c"] = 7;
    std::map<int, long long> m; m[1] = 5LL << 30; m[2] = 9LL << 31;
    Tally<int> t; Fix f = {3};
    t.bump(at, std::string("c")); t.bump(at, std::string("d")); t.look(at, std::string("a")); t.look(at, std::string("b")); t.look(at, std::string("c"));
    int s1 = t.n; t.wide(m, 1); t.wide(m, 2L); t.wide(m, (short)3); int s2 = t.n;
    t.big(f, 1); int s3 = t.n; t.uc(f, 1); int s4 = t.n; t.half(f, 1); int s5 = t.n; t.flag(f, 7); int s6 = t.n; t.str(f, 1); int s7 = t.n; t.ptr(f, 4); int s8 = t.n;
    t.two(at, std::string("c")); t.two(at, std::string("zz")); int s9 = t.n; t.shadow(f, 1);
    printf("%d %d %d %d %d %d %d %d %d %d %d %d %d\n", s1, s2, s3, s4, s5, s6, s7, s8, s9, t.n, at["c"], has(at, "d"), cnt(m));
    return 0;
}
