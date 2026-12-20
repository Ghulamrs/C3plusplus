#include <cstdio>
#include <vector>
struct Item { int v; Item(int x) : v(x) {} Item(const Item &o) : v(o.v) {} };
int main() {
    std::vector<Item> items;
    items.push_back(Item(1)); items.push_back(Item(2));
    int s = 0;
    for (Item x : items) s += x.v;
    std::printf("%d\n", s);
    return 0;
}
