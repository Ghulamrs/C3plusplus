#include <cstdio>
struct Mem { int n; bool operator<(const Mem &o) const { return n < o.n; } };
template <class K, class V> struct Entry { K key; V value; };
template <class K, class V> bool before(const Entry<K, V> &a, const Entry<K, V> &b) { return a.key < b.key; }
int main() {
    Entry<Mem, int> e = {{3}, 1}, f = {{4}, 2};
    printf("%d %d\n", before(e, f), before(f, e));
    return 0;
}
