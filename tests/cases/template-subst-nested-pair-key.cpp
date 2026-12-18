#include <cstdio>
#include <map>
#include <utility>
#include <vector>

typedef std::map<std::pair<std::pair<unsigned long, std::vector<const int *> >, std::vector<long long> >, int> Trials;

int main() {
    static const int one = 1, two = 2;
    Trials asked;
    std::vector<const int *> binding(1, &one);
    std::vector<long long> values(2, 7);
    int &n = asked[std::make_pair(std::make_pair(3ul, binding), values)];
    n++;
    binding.push_back(&two);
    asked[std::make_pair(std::make_pair(3ul, binding), values)] += 5;
    asked[std::make_pair(std::make_pair(3ul, binding), values)] += 1;
    for (Trials::const_iterator i = asked.begin(); i != asked.end(); ++i)
        std::printf("%lu %d %d\n", i->first.first.second.size(), static_cast<int>(i->first.second[1]), i->second);
    return 0;
}
