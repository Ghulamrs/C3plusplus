#include <cstdio>
#include <vector>
struct Block { int idom, tag; };
template <class E, int N> struct Flow {
    std::vector<Block> blocks; E mark;
    int meet(int p, int q) {
        std::vector<int> post(blocks.size(), 0);
        for (int i = 0; i < (int)post.size(); i++) post[i] = (int)post.size() - i;
        int steps = 0;
        auto intersect = [&](int x, int y) -> int {
            while (x != y) {
                while (post[x] < post[y]) x = blocks[x].idom;
                while (post[y] < post[x]) y = blocks[y].idom;
                steps += N;
            }
            return x + (int)sizeof(E);
        };
        int first = intersect(p, q);
        auto again = [&]() { return intersect(q, p) + steps; };
        return first * 1000 + again();
    }
    template <class U> int tmeet(U p) {
        int total = 0;
        auto each = [&](const Block &b) { total += b.idom + (int)p; };
        for (std::size_t i = 0; i < blocks.size(); i++) each(blocks[i]);
        return total;
    }
};
int main() {
    Flow<char, 2> f; Flow<long, 3> g;
    const int up[] = { 0, 0, 1, 1, 2 };
    for (int i = 0; i < 5; i++) { Block b = { up[i], i }; f.blocks.push_back(b); g.blocks.push_back(b); }
    std::printf("%d %d %d %d %d %d\n", f.meet(3, 4), f.meet(4, 2), g.meet(3, 2), g.meet(4, 3), f.tmeet(1), g.tmeet('a'));
    return 0;
}
