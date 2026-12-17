#include <cstdio>
#include <vector>

struct Effects { int w; bool keep; };
struct Block { int begin, end; };

template <class E>
struct FlowOf {
    std::vector<Block> blocks;
    std::vector<Effects> effects;
};

template <class E, class Fn>
int live(std::vector<E> &s, FlowOf<E> &f, Fn idle) {
    int n = 0;
    for (int b = 0; b < static_cast<int>(f.blocks.size()); ++b) {
        const Block &blk = f.blocks[b];
        for (int k = blk.begin; k < blk.end; ++k) {
            const Effects &e = f.effects[k];
            E &en = s[k];
            if (!e.keep && !idle(en)) n += e.w;
        }
    }
    return n;
}

template <class E>
int weight(const FlowOf<E> &f) {
    int n = 0;
    for (unsigned k = 0; k < f.effects.size(); ++k) {
        const Effects &e = f.effects[k];
        n += e.w;
    }
    return n;
}

struct Idle { bool operator()(int v) const { return v == 0; } };

int main() {
    std::vector<int> s(4, 1);
    s[1] = 0;
    FlowOf<int> f;
    Block a = {0, 2}, b = {2, 4};
    f.blocks.push_back(a);
    f.blocks.push_back(b);
    for (int k = 0; k < 4; ++k) {
        Effects e = {k + 1, k == 2};
        f.effects.push_back(e);
    }
    std::printf("%d %d\n", live(s, f, Idle()), weight(f));
    return 0;
}
