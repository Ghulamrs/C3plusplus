// `delete at.n_` - a hash table's erase freeing the node an iterator local holds, the read leaving the iterator's class open:
// the node's destructor run where its value has one, then the global operator delete.
#include <stdio.h>
#include <string>
#include <unordered_map>
#include <unordered_set>

int main() {
    std::unordered_set<int> a;
    for (int i = 0; i < 20; i++) a.insert(i);
    a.erase(a.find(3));
    a.erase(7);
    std::unordered_map<std::string, std::string> m;
    m["x"] = "1";
    m["y"] = "2";
    m["z"] = "3";
    m.erase(m.find("y"));
    m.erase("q");
    std::unordered_set<std::string> s;
    s.insert("p");
    s.insert("q");
    s.erase(s.find("p"));
    printf("%d %d %d %d %d %s\n", (int)a.size(), (int)a.count(3), (int)a.count(4), (int)m.size(), (int)s.size(), m["z"].c_str());
    return 0;
}
