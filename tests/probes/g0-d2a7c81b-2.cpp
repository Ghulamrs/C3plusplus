#include <cstdio>
#include <algorithm>
#include <vector>
#include <functional>
struct Key { int k; int tie; bool operator<(const Key &o) const { return k < o.k; } };
template <class T> struct Rev { bool operator()(const T &a, const T &b) const { return b < a; } };
template <class T> struct Counting { int *n; bool operator()(const T &a, const T &b) const { if (n) ++*n; return a < b; } };
template <class T, int N> void sortAll(T (&a)[N]) {
    std::sort(a, a + N);
    std::stable_sort(a, a + N, Rev<T>());
    std::sort(a, a + N, Counting<T>());
}
template <class T> T pickMax(const std::vector<T> &v) { return *std::max_element(v.begin(), v.end(), Rev<T>()) + *std::min_element(v.begin(), v.end()); }
template <class T> int stable(std::vector<T> v) { std::stable_sort(v.begin(), v.end()); int r = 0; for (unsigned i = 0; i < v.size(); i++) r = r * 10 + v[i].tie; return r; }
int main() {
    int a[9]; double d[9]; Key s[9]; unsigned char u[9];
    for (int i = 0; i < 9; i++) { a[i] = (i * 5) % 9 - 4; d[i] = ((i * 4) % 9) / 2.0; s[i].k = (i * 7) % 3; s[i].tie = i; u[i] = (unsigned char)(i * 77); }
    sortAll(a); sortAll(d); sortAll(u);
    for (int i = 0; i < 9; i++) printf("%d %g %d ", a[i], d[i], u[i]);
    std::vector<int> v(a, a + 9); std::vector<double> w(d, d + 9); std::vector<Key> ks(s, s + 9);
    printf("\n%d %g %d\n", pickMax(v), pickMax(w), stable(ks));
    return 0;
}
