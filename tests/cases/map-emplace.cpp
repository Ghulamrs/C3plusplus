// std::map::emplace from a key and a value: the element is made where the key is new, and an existing key keeps its
// value, the answer saying which.
#include <cstdio>
#include <map>
#include <string>
#include <vector>

int main() {
    std::map<std::vector<int>, int> ids;
    std::vector<int> a(2, 1), b(1, 5);
    const bool first = ids.emplace(a, 0).second;
    const bool second = ids.emplace(b, 1).second;
    std::pair<std::map<std::vector<int>, int>::iterator, bool> again = ids.emplace(a, 9);
    std::map<std::string, int> names;
    names.emplace("x", 3);
    std::printf("%d %d %d %d %d %d %d\n", first, second, again.second, again.first->second, (int)ids.size(), ids[b], names["x"]);
    return 0;
}
