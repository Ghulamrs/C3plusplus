#include <cstdio>
#include <map>
#include <set>
struct K { int a; K(int x = 0) : a(x) {} bool operator<(const K &o) const { return a < o.a; } };
int main() {
    std::map<K, double> m;
    m[K(1)] = 1.5; m[K(5)] = 2.5; m[K(3)] = 4.0;
    const std::map<K, double> &cm = m;
    std::map<K, double>::const_reverse_iterator cr = cm.rbegin();
    std::map<K, double>::reverse_iterator r = m.rbegin(), e = m.rend();
    double s = 0; int n = 0;
    for (; r != e; ++r) { s = s * 2 + r->second; n = n * 10 + r->first.a; }
    std::set<long long> st; st.insert(4); st.insert(40); st.insert(-2);
    std::set<long long>::reverse_iterator sr = st.rbegin();
    long long top = *sr; ++sr;
    std::printf("%d %g %d %g %lld %lld\n", n, s, cr->first.a, cr->second, top, *sr);
    return 0;
}
