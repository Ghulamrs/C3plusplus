// R5: an operator over a class member of a pair-like class - `a.first < b.first` over strings, bound by reference.
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

struct Tag {
    int n;
};
bool operator<(const Tag &a, const Tag &b) { return a.n < b.n; }
bool operator==(const Tag &a, const Tag &b) { return a.n == b.n; }

template <class K, class V>
struct Entry {
    K key;
    V value;
};

template <class K, class V>
bool before(const Entry<K, V> &a, const Entry<K, V> &b) {
    return a.key < b.key || (!(b.key < a.key) && a.value < b.value);
}

template <class K, class V>
bool same(const Entry<K, V> &a, const Entry<K, V> &b) { return a.key == b.key && a.value == b.value; }

int main() {
    std::pair<std::string, int> p("ab", 1), q("ab", 2), r("b", 0);
    Entry<Tag, int> e = {{3}, 1}, f = {{3}, 2}, g = {{1}, 9};
    std::printf("%d %d %d %d %d\n", p < q, q < p, p < r, p == q, p == p);
    std::printf("%d %d %d %d\n", before(e, f), before(f, g), same(e, e), same(e, f));
    typedef std::pair<std::pair<int, std::string>, std::vector<int> > Nested;
    const Nested m(std::make_pair(3, std::string("x")), std::vector<int>(1, 2)), n(std::make_pair(3, std::string("y")), std::vector<int>(1, 2));
    std::printf("%d %d %d\n", m < n, n < m, m == m);
    return 0;
}
