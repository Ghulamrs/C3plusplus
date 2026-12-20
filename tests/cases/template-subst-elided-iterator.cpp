#include <cstdio>
#include <map>
#include <string>

static bool has(const std::map<std::string, int> &m, const std::string &k) { return m.find(k) != m.end() && m.find(k)->second > 0; }

template <class E> struct Tally {
    int n = 0;
    template <class K> void look(const std::map<std::string, int> &at, K key) {
        const std::map<std::string, int>::const_iterator pad = at.find(key);
        if (pad != at.end()) n += pad->second;
    }
};

int main() {
    std::map<std::string, int> at;
    at["a"] = 5;
    at["c"] = 7;
    Tally<int> t;
    t.look(at, std::string("a"));
    t.look(at, std::string("b"));
    t.look(at, std::string("c"));
    std::printf("%d %d\n", t.n, has(at, "b"));
}
