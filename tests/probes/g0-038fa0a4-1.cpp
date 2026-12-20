#include <cstdio>
int copies = 0, dtors = 0;
struct ByVal { int n; ByVal(int x) : n(x) {} ByVal(const ByVal &o) : n(o.n) { copies++; } ~ByVal() { dtors++; } };
bool operator<(ByVal a, ByVal b) { return a.n < b.n; }
bool operator==(ByVal a, const ByVal &b) { return a.n == b.n; }
struct Mem { int n; bool operator<(const Mem &o) const { return n < o.n; } bool operator==(const Mem &o) { return n == o.n + 1; } bool operator==(const Mem &o) const { return n == o.n; } };
struct Conv { int n; operator int() const { return n; } };
struct Base { int n; };
struct Der : Base { int extra; };
bool operator<(const Base &a, const Base &b) { return a.n < b.n; }
bool operator==(const Base &a, const Base &b) { return a.n == b.n; }
template <class K, class V> struct Entry { K key; V value; };
template <class K, class V> bool before(const Entry<K, V> &a, const Entry<K, V> &b) { return a.key < b.key || (!(b.key < a.key) && a.value < b.value); }
template <class K, class V> bool same(const Entry<K, V> &a, const Entry<K, V> &b) { return a.key == b.key && a.value == b.value; }
template <class K, class V> bool samem(Entry<K, V> &a, Entry<K, V> &b) { return a.key == b.key && a.value == b.value; }
template <class K, class V> bool mixed(Entry<K, V> &a, const Entry<K, V> &b) { return a.key == b.key; }
template <class K, class V> void all(const char *tag, K k1, K k2, V v1, V v2) {
    Entry<K, V> e = {k1, v1}, f = {k1, v2}, g = {k2, v1};
    printf("%s %d %d %d %d %d %d %d %d %d\n", tag, before(e, f), before(f, e), before(f, g), before(g, f), same(e, e), same(e, f), samem(e, e), samem(e, g), mixed(e, e));
}
int main() {
    {
        all("byval", ByVal(3), ByVal(1), 1, 2);
        Mem m3 = {3}, m1 = {1}; all("mem", m3, m1, 1.5, 2.5);
        Conv c3 = {3}, c1 = {1}; all("conv", c3, c1, 'a', 'b');
        Der d3, d1; d3.n = 3; d1.n = 1; all("der", d3, d1, d1, d3);
        all("nest", m3, m1, c1, c3);
    }
    printf("%d\n", copies - dtors);
    return 0;
}
