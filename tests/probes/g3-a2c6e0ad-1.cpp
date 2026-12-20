#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>
int main() {
    typedef std::pair<std::pair<std::string, int>, double> K1;
    typedef std::pair<int, std::pair<std::pair<char, long long>, std::string> > K2;
    typedef std::pair<std::pair<int, int>, std::pair<int, int> > K3;
    std::map<K1, int> m1; std::map<K2, std::vector<int> > m2; std::set<K3> s3; std::map<std::pair<std::pair<int, int>, int>, std::pair<std::pair<int, int>, int> > m4;
    m1[std::make_pair(std::make_pair(std::string("b"), 2), 0.5)] = 1; m1[K1(std::pair<std::string, int>("a", 9), 1.5)] += 4; m1[std::make_pair(std::make_pair(std::string("b"), 2), 0.5)] += 10;
    m2[std::make_pair(3, std::make_pair(std::make_pair('x', 5LL), std::string("s")))].push_back(7); m2[K2(3, std::make_pair(std::make_pair('x', 5LL), std::string("s")))].push_back(8); m2[K2(1, std::make_pair(std::make_pair('y', 6LL), std::string("")))];
    s3.insert(std::make_pair(std::make_pair(1, 2), std::make_pair(3, 4))); s3.insert(K3(std::make_pair(1, 2), std::make_pair(3, 3))); s3.insert(K3(std::make_pair(1, 2), std::make_pair(3, 4)));
    m4[std::make_pair(std::make_pair(1, 2), 3)] = std::make_pair(std::make_pair(4, 5), 6);
    std::map<K1, int> c1(m1); std::vector<std::pair<K1, int> > v1(m1.begin(), m1.end()); std::pair<const K2, std::vector<int> > e2(*m2.begin()); K3 first3 = *s3.begin();
    std::printf("%d %s %d %d %d %d %d %d %c %d %d %d %d %d %s %d\n", (int)m1.size(), m1.begin()->first.first.first.c_str(), m1.begin()->second, c1[K1(std::make_pair(std::string("b"), 2), 0.5)], (int)m2.size(),
        (int)m2[K2(3, std::make_pair(std::make_pair('x', 5LL), std::string("s")))].size(), (int)s3.size(), first3.second.second, e2.first.second.first.first, (int)e2.second.size(), m4.begin()->second.first.second, (int)v1.size(), v1[1].second, v1[0].first.first.second, v1[1].first.first.first.c_str(), (int)m4.count(std::make_pair(std::make_pair(1, 2), 3)));
    return 0;
}
