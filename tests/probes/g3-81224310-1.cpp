#include <cstdio>
#include <string>
#include <utility>
#include <algorithm>
#include <vector>
int main() {
    typedef std::pair<int, int> II; typedef std::pair<II, II> P4; typedef std::pair<P4, P4> P8; typedef std::pair<std::pair<std::string, long>, std::pair<double, char> > Mix;
    P4 a(II(1, 2), II(3, 4)), b(II(1, 2), II(3, 5)), c(II(1, 3), II(0, 0));
    P8 x(a, b), y(a, c), z(b, a);
    Mix m(std::make_pair(std::string("k"), 5L), std::make_pair(1.5, 'c')), n(std::make_pair(std::string("k"), 5L), std::make_pair(1.5, 'd')), o(std::make_pair(std::string("j"), 9L), std::make_pair(9.5, 'z'));
    std::pair<std::pair<II, long>, std::pair<II, std::string> > u(std::make_pair(II(1, 1), 2L), std::make_pair(II(0, 0), std::string("a"))), v(std::make_pair(II(1, 1), 2L), std::make_pair(II(0, 0), std::string("b")));
    std::vector<P4> vs; vs.push_back(c); vs.push_back(b); vs.push_back(a); std::sort(vs.begin(), vs.end());
    std::vector<Mix> ms; ms.push_back(n); ms.push_back(m); ms.push_back(o); std::sort(ms.begin(), ms.end());
    std::printf("%d%d%d%d %d%d%d%d %d%d%d%d %d%d %d%d%d %d%d%d%d %d%d %d %c %s\n", a < b, b < a, a < c, c < a, x < y, y < x, x < z, z < x, m < n, n < m, o < m, m < o, u < v, v < u,
        a == a, a == b, a != b, a <= b, a >= b, b > a, x >= x, x == x, m != n, vs[0].second.second, ms[2].second.second, ms[0].first.first.c_str());
    return 0;
}
