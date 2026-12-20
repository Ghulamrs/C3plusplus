#include <cstdio>
#include <vector>
template <class T> struct Graph {
    T base;
    std::vector<int> next;
    int reached() {
        std::vector<bool> seen(next.size(), false);
        int n = 0;
        for (std::size_t k = 0; k < next.size(); ++k)
            if (!seen[k]) { seen[k] = true; n++; }
        return n;
    }
};
template <class E> int marked(const std::vector<E> &s) {
    std::vector<bool> open;
    int n = 0;
    for (std::size_t k = 0; k < s.size(); ++k) {
        const bool big = s[k] > 2;
        if (s[k] > 1) open.push_back(big);
        else if (!open.empty()) { n += open.back() ? 2 : 1; open.pop_back(); }
    }
    return n;
}
template <class E> int first(const std::vector<E> &s) {
    Graph<int> g;
    const int m = static_cast<int>(s.size());
    g.next.push_back(m);
    return g.reached();
}
int main() {
    std::vector<int> v;
    v.push_back(3); v.push_back(1); v.push_back(2); v.push_back(0);
    std::printf("%d %d\n", marked(v), first(v));
}
