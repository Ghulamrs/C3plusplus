// `erase(const_iterator(at))` - a hash table's erase by key, the iterator converted by the iterator's constructor template and
// passed by value: the template made for it, the temporary copied into the parameter after the call's result.
#include <stdio.h>
#include <string>
#include <unordered_map>
#include <unordered_set>

int main() {
    std::unordered_set<int> a;
    for (int i = 0; i < 12; i++) a.insert(i * 3);
    int gone = (int)a.erase(9) + (int)a.erase(10) + (int)a.erase(0);
    std::unordered_map<int, long> m;
    for (int i = 0; i < 6; i++) m[i] = i * 100L;
    int left = (int)m.erase(2) + (int)m.erase(2);
    std::unordered_map<std::string, std::string> w;
    w["x"] = "1";
    w["y"] = "2";
    int named = (int)w.erase("y") + (int)w.erase("q");
    printf("%d %d %d %d %d %d %d %ld %s\n", gone, (int)a.size(), (int)a.count(9), left, (int)m.size(), named, (int)w.size(), m[5], w["x"].c_str());
    return 0;
}
