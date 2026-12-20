#include <map>
#include <string>
#include <utility>
#include <vector>
#include <cstdio>

int main() {
    std::map<std::pair<int, std::string>, int> m;
    m[std::make_pair(2, std::string("bb"))] = 5;
    m[std::make_pair(1, std::string("a"))] = 7;
    std::vector<std::pair<std::pair<int, std::string>, int> > v;
    for (std::map<std::pair<int, std::string>, int>::const_iterator it = m.begin(); it != m.end(); ++it) {
        std::pair<std::pair<int, std::string>, int> e(*it);
        v.push_back(e);
    }
    int sum = 0;
    for (std::size_t i = 0; i < v.size(); i++) sum += v[i].first.first * 10 + static_cast<int>(v[i].first.second.size()) + v[i].second;
    std::printf("%d %d %s\n", static_cast<int>(v.size()), sum, v[0].first.second.c_str());
    return 0;
}
