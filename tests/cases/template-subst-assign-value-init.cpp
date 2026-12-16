#include <cstdio>
#include <vector>

struct Block {
    int begin = 0, end = -1;
    std::vector<int> marks;
};

template <class E> struct Flow {
    std::vector<Block> blocks;
    template <class Fn> void build(int n, Fn cut) {
        Block cur;
        for (int k = 0; k < n; ++k) {
            cur.marks.push_back(k);
            if (cut(k)) {
                cur.end = k;
                blocks.push_back(cur);
                cur = Block();
                cur.begin = k + 1;
            }
        }
        blocks.push_back(cur);
    }
};

static bool third(int k) { return k % 3 == 2; }

int main() {
    Flow<int> g;
    g.build(8, third);
    std::printf("%d %d %d %d\n", static_cast<int>(g.blocks.size()), g.blocks[1].begin, g.blocks[1].end,
                static_cast<int>(g.blocks.back().marks.size()));
}
