// std::make_move_iterator over a vector's reverse iterators: the boxes are moved, in reverse, into another vector,
// each one left emptied by its move constructor.
#include <cstdio>
#include <iterator>
#include <vector>

struct Box {
    int v;
    explicit Box(int i) : v(i) {}
    Box(const Box &o) : v(o.v) {}
    Box(Box &&o) : v(o.v) { o.v = -1; }
    Box &operator=(const Box &o) { v = o.v; return *this; }
};

int main() {
    std::vector<Box> from;
    for (int i = 1; i <= 3; i++) from.push_back(Box(i));
    std::vector<Box> into;
    into.push_back(Box(0));
    into.insert(into.end(), std::make_move_iterator(from.rbegin()), std::make_move_iterator(from.rend()));
    for (std::size_t i = 0; i < into.size(); i++) std::printf("%d ", into[i].v);
    std::printf("|");
    for (std::size_t i = 0; i < from.size(); i++) std::printf(" %d", from[i].v);
    std::move_iterator<int *> m = std::make_move_iterator((int *)0);
    std::printf(" | %d\n", m == std::make_move_iterator((int *)0));
    return 0;
}
