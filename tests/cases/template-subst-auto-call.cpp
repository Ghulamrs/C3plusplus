#include <cstdio>
#include <map>
#include <string>

static bool has(const std::map<std::string, int> &m, const std::string &k) { return m.find(k) != m.end() && m.find(k)->second > 0; }

struct Key { std::string name; int weight; };

template <class E> struct Tally {
    int n = 0;
    void add(int v) { n += v; }
    template <class K> void look(const std::map<std::string, int> &at, K key) {
        const auto pad = at.find(key);
        if (pad != at.end()) n += pad->second;
    }
    template <class K> void bump(std::map<std::string, int> &at, K key) {
        auto pad = at.find(key);
        if (pad != at.end()) pad->second += 10;
    }
    template <class K> void weigh(const std::map<std::string, int> &at, K key) {
        const auto pad = at.find(key.name);
        if (pad != at.end()) add(pad->second * key.weight);
    }
};

int main() {
    std::map<std::string, int> at;
    at["a"] = 5;
    at["c"] = 7;
    Tally<int> t;
    t.bump(at, std::string("c"));
    t.bump(at, std::string("d"));
    t.look(at, std::string("a"));
    t.look(at, std::string("b"));
    t.look(at, std::string("c"));
    t.weigh(at, Key{"a", 2});
    t.weigh(at, Key{"b", 3});
    std::printf("%d %d %d\n", t.n, at["c"], has(at, "d"));
}
