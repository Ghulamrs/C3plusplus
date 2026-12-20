#include <cstdio>
struct Conv { int n; operator int() const { return n; } };
struct Base { int n; };
struct Der : Base { int extra; };
bool operator<(const Base &a, const Base &b) { return a.n < b.n; }
template <class K, class V> struct Entry { K key; V value; };
template <class K, class V> bool before(const Entry<K, V> &a, const Entry<K, V> &b) { return a.key < b.key; }
int main() {
    Conv c3 = {3}, c4 = {4};
    Der d3, d4; d3.n = 3; d4.n = 4;
    Entry<Conv, int> e = {c3, 1}, f = {c4, 2};
    Entry<Der, int> g = {d3, 1}, h = {d4, 2};
    printf("%d %d %d %d\n", before(e, f), before(f, e), before(g, h), before(h, g));
    return 0;
}
