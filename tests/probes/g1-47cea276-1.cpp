#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>
template <class A, class B> struct Pair2 { A a; B b; Pair2() : a(), b() {} int sum() const { return static_cast<int>(a) + static_cast<int>(b); } };
template <class T> struct Graph {
    T base;
    std::vector<int> next;
    int reached() {
        std::vector<bool> seen(next.size(), false);
        std::map<int, long long> m;
        std::set<char> cs;
        Pair2<char, long long> p;
        p.a = 3; p.b = 4;
        int n = p.sum();
        for (std::size_t k = 0; k < next.size(); ++k)
            if (!seen[k]) { seen[k] = true; m[next[k]] += 2; cs.insert(static_cast<char>(k)); n++; }
        return n + static_cast<int>(m.size() + cs.size());
    }
};
template <class E> int marked(const std::vector<E> &s) {
    std::vector<bool> open;
    std::map<int, long long> m;
    Pair2<char, long long> p;
    int n = p.sum();
    for (std::size_t k = 0; k < s.size(); ++k) {
        const bool big = s[k] > 2;
        m[static_cast<int>(s[k])]++;
        if (s[k] > 1) open.push_back(big);
        else if (!open.empty()) { n += open.back() ? 2 : 1; open.pop_back(); }
    }
    return n + static_cast<int>(m.size());
}
template <class E> int first(const std::vector<E> &s) {
    Graph<int> g;
    std::set<char> cs;
    cs.insert('a');
    const int m = static_cast<int>(s.size());
    g.next.push_back(m);
    g.next.push_back(m + 1);
    return g.reached() + static_cast<int>(cs.size());
}
int main() {
    std::vector<int> v;
    v.push_back(3); v.push_back(1); v.push_back(2); v.push_back(0);
    std::vector<long long> w(v.begin(), v.end());
    std::printf("%d %d %d %d\n", marked(v), first(v), marked(w), first(w));
    return 0;
}
