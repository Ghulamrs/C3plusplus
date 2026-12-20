#include <cstdio>
int copies = 0;
struct ByVal { int n; ByVal(int x) : n(x) {} ByVal(const ByVal &o) : n(o.n) { copies++; } };
bool operator<(ByVal a, ByVal b) { return a.n < b.n; }
template <class K, class V> struct Entry { K key; V value; };
template <class K, class V> bool before(const Entry<K, V> &a, const Entry<K, V> &b) { return a.key < b.key; }
int main() {
    Entry<ByVal, int> e = {ByVal(3), 1}, f = {ByVal(4), 2};
    copies = 0;
    bool x = before(e, f), y = before(f, e);
    printf("%d %d %d\n", x, y, copies);
    return 0;
}
