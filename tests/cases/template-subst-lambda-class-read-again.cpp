#include <cstdio>
#include <vector>

struct Mark { int hits; };
struct Edge { int from, to; };
struct Span { int first, last; };

struct Block {
    int idom;
    int tag;
};

template <class E> struct Flow {
    std::vector<Block> blocks;
    E mark;
    int meet(int p, int q) {
        std::vector<int> post(blocks.size(), 0);
        for (int i = 0; i < static_cast<int>(post.size()); i++) post[i] = static_cast<int>(post.size()) - i;
        int steps = 0;
        auto intersect = [&](int x, int y) {
            while (x != y) {
                while (post[x] < post[y]) x = blocks[x].idom;
                while (post[y] < post[x]) y = blocks[y].idom;
                steps++;
            }
            return x;
        };
        return intersect(p, q) * 10 + steps;
    }
    int marked() const {
        std::vector<Mark> marks(blocks.size());
        std::vector<Edge> edges(marks.size() + 1);
        std::vector<Span> spans(edges.size() + 1);
        return static_cast<int>(spans.size());
    }
};

int main() {
    Flow<char> f;
    const int up[] = { 0, 0, 1, 1, 2 };
    for (int i = 0; i < 5; i++) {
        Block b = { up[i], i };
        f.blocks.push_back(b);
    }
    Flow<long> g;
    g.blocks = std::vector<Block>(2);
    g.blocks[0].idom = 0, g.blocks[1].idom = 0;
    std::printf("%d %d %d %d %d\n", f.meet(3, 4), f.meet(4, 2), f.meet(3, 2), g.meet(1, 0), f.marked());
    return 0;
}
