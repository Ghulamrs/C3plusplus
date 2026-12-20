#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>
struct Base { int b; Base(int x = 0) : b(x) {} };
struct Der : Base { int d; Der(int x = 0, int y = 0) : Base(x), d(y) {} bool operator<(const Der &o) const { return b < o.b || (b == o.b && d < o.d); } };
int main() {
    typedef std::pair<std::string, std::string> SS;
    typedef std::pair<SS, std::vector<int> > Key3;
    std::map<SS, std::pair<int, double> > m;
    m[SS("k", "v")] = std::make_pair(3, 0.5);
    m[std::make_pair(std::string("a"), std::string("z"))] = std::pair<int, double>(4, 1.5);
    std::vector<std::pair<SS, std::pair<int, double> > > v(m.begin(), m.end());
    std::map<Der, Der> dm; dm[Der(2, 3)] = Der(4, 5); dm[Der(1, 9)] = Der(6, 7);
    std::pair<const Der, Der> first(*dm.begin());
    std::pair<Der, Der> copy(first);
    std::map<Der, Der> dm2(dm);
    std::map<std::pair<char, std::pair<long long, short> >, int> deep;
    deep[std::make_pair('c', std::make_pair(5LL, (short)2))] = 8;
    std::pair<std::pair<char, std::pair<long long, short> >, int> dcopy(*deep.begin());
    std::printf("%d %s%s %d %g %d %d %d %d %d %c %lld %d\n", (int)v.size(), v[0].first.first.c_str(), v[1].first.second.c_str(), v[1].second.first, v[0].second.second,
        first.first.d, copy.second.b, (int)dm2.size(), dm2.begin()->second.d, (int)dm2.count(Der(2, 3)), dcopy.first.first, dcopy.first.second.first, dcopy.second);
    return 0;
}
