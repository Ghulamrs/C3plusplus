#include <cstdio>
#include <vector>
struct Live {
    unsigned regs = 5;
    bool flags = false;
};
struct Blk { int n = 0; Live in, out; };
template <class E> struct Flow {
    std::vector<Blk> blocks;
    void reset() { for (Blk &b : blocks) b.in = Live(); }
    unsigned fresh() const { Live l = Live(); return l.regs + (l.flags ? 1 : 0); }
};
int main() {
    Flow<int> f;
    Blk x;
    x.in.regs = 9;
    f.blocks.push_back(x);
    f.blocks.push_back(x);
    f.reset();
    std::printf("%u %u %u\n", f.blocks[0].in.regs, f.blocks[1].in.regs, f.fresh());
}
