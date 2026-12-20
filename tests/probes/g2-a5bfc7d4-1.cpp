#include <cstdio>
#include <utility>
#include <string>
#include <map>
#include <set>
int main() {
    typedef std::pair<int, int> II;
    std::pair<II, II> a(II(1, 2), II(3, 4)), b(II(1, 2), II(3, 5)), c(II(1, 3), II(0, 0));
    std::pair<std::string, II> s(std::string("ab"), II(1, 1)), t(std::string("ab"), II(1, 2));
    std::pair<std::pair<std::string, int>, long> u(std::make_pair(std::string("x"), 1), 5L), v(std::make_pair(std::string("x"), 2), 1L);
    std::pair<std::pair<II, II>, II> d(a, II(1, 1)), e(b, II(0, 0));
    std::printf("%d %d %d %d %d %d\n", a < b, b < a, a < c, c < a, a == b, a != b);
    std::printf("%d %d %d %d %d %d\n", s < t, t < s, u < v, v < u, s == t, u != v);
    std::printf("%d %d %d %d %d %d\n", d < e, e < d, a <= b, a >= b, a > b, d == e);
    std::map<std::pair<II, int>, int> m;
    m[std::make_pair(II(2, 1), 0)] = 1;
    m[std::make_pair(II(1, 9), 5)] = 2;
    m[std::make_pair(II(1, 9), 3)] = 3;
    std::set<std::pair<II, II> > st;
    st.insert(b); st.insert(a); st.insert(c); st.insert(a);
    int k = 0;
    for (std::map<std::pair<II, int>, int>::iterator i = m.begin(); i != m.end(); ++i) k = k * 10 + i->second;
    std::printf("%d %d %d\n", k, (int)st.size(), st.begin()->second.second);
    return 0;
}
