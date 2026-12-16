#include <cstdio>
#include <map>
#include <string>

struct Key { std::string name; int weight; };

template <class E> struct Tally {
    std::map<std::string, int> at;
    int n = 0;
    void add(int v) { n += v; }
    template <class K> void scaled(const K &key) {
        const auto pad = at.find(key.name);
        add(pad->second * key.weight);
    }
    template <class K> void offset(const K &key) {
        auto pad = at.find(key.name);
        add(key.weight + pad->second);
    }
};

int main() {
    Tally<int> t;
    t.at["a"] = 5;
    t.at["b"] = 7;
    t.scaled(Key{"a", 3});
    t.offset(Key{"b", 100});
    std::printf("%d\n", t.n);
}
