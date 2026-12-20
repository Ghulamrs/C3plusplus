#include <cstdio>
#include <map>
#include <string>
struct Key { std::string name; int weight; long long big; double frac; unsigned char uc; };
template <class E> struct Tally {
    std::map<std::string, int> at;
    std::map<std::string, long long> wide;
    long long n = 0;
    void add(int v) { n += v; }
    void addL(long long v) { n += v * 2; }
    void addD(double v) { n += (long long)(v * 100); }
    void both(int a, long long b) { n += a * 1000 + b; }
    void over(int v) { n += v; }
    void over(long long v) { n += v + 1000000; }
    void over(double v) { n += (long long)v + 2000000; }
    template <class K> void scaled(const K &key) { const auto pad = at.find(key.name); add(pad->second * key.weight); }
    template <class K> void offset(const K &key) { auto pad = at.find(key.name); add(key.weight + pad->second); }
    template <class K> void wideMul(const K &key) { const auto pad = wide.find(key.name); addL(pad->second * key.weight); }
    template <class K> void frac(const K &key) { const auto pad = at.find(key.name); addD(pad->second * key.frac); }
    template <class K> void mixed(const K &key) { const auto pad = at.find(key.name); both(pad->second - key.weight, pad->second + key.big); }
    template <class K> void ovInt(const K &key) { const auto pad = at.find(key.name); over(pad->second * key.weight); }
    template <class K> void ovLong(const K &key) { const auto pad = at.find(key.name); over(pad->second * key.big); }
    template <class K> void ovDbl(const K &key) { const auto pad = at.find(key.name); over(pad->second * key.frac); }
    template <class K> void ovUc(const K &key) { const auto pad = at.find(key.name); over(pad->second + key.uc); }
    template <class K> void cmp(const K &key) { const auto pad = at.find(key.name); add(pad->second > key.weight); add(-pad->second); add(pad->second << 2); add(pad->second % key.weight); }
};
int main() {
    Tally<int> t;
    t.at["a"] = 5; t.at["b"] = 7; t.wide["a"] = 1LL << 33; t.wide["b"] = 3;
    Key a = {"a", 3, 1LL << 35, 0.25, 200}, b = {"b", 100, 5, 1.5, 3};
    long long s[10]; int i = 0;
    t.scaled(a); s[i++] = t.n; t.offset(b); s[i++] = t.n; t.wideMul(a); s[i++] = t.n; t.frac(b); s[i++] = t.n; t.mixed(a); s[i++] = t.n;
    t.ovInt(b); s[i++] = t.n; t.ovLong(a); s[i++] = t.n; t.ovDbl(b); s[i++] = t.n; t.ovUc(a); s[i++] = t.n; t.cmp(b); s[i++] = t.n;
    for (int k = 0; k < i; k++) printf("%lld ", s[k]);
    printf("\n");
    return 0;
}
