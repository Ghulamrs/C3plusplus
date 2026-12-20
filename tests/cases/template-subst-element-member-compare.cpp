#include <cstdio>
#include <string>
#include <vector>

struct Item { std::string name; int n = 0; };

template <class T> struct Index {
    int misses(const std::vector<T> &v) const {
        const std::string want(1, 'b');
        int k = 0;
        for (std::size_t i = 0; i < v.size(); ++i)
            if (v[i].name != want) k += v[i].n;
        return k;
    }
};

int main() {
    std::vector<Item> v(4);
    v[0].name = "a"; v[1].name = "b"; v[2].name = "c"; v[3].name = "b";
    for (std::size_t i = 0; i < v.size(); ++i) v[i].n = static_cast<int>(i) + 1;
    Index<Item> x;
    std::printf("%d\n", x.misses(v));
}
