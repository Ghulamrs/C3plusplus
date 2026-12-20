#include <cstdio>
#include <vector>

struct Key {
    int a, b;
    bool operator==(const Key &o) const { return a == o.a && b == o.b; }
};

int main() {
    std::vector<Key> x, y;
    Key k = { 1, 2 };
    x.push_back(k); y.push_back(k);
    int same = x == y;
    y[0].b = 3;
    std::printf("%d %d\n", same, static_cast<int>(x == y));
    return 0;
}
