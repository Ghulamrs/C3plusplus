// A class no binding changes, used in a member of a class template the read makes ([temp.nondep]): a member call on a local or a
// parameter of it, over `v[i].m` and `v[i]` of a vector of it, its assignment from a local, and its operator != - as the optimizer's
// dataflow solver.
#include <cstdio>
#include <vector>

struct Live {
    unsigned bits;
    Live() : bits(0) {}
    void join(const Live &o) { bits |= o.bits; }
    void step(const Live &kill) { bits &= ~kill.bits; }
    bool operator!=(const Live &o) const { return bits != o.bits; }
};
struct Blk {
    Live in, out;
    std::vector<int> succs;
};

template <class E> struct Flow {
    std::vector<Blk> blocks;
    std::vector<Live> kills, gens;
    E rounds;
    void pads(int b, Live &live) const {
        for (int s : blocks[b].succs) live.join(blocks[s].in);
    }
    void solve() {
        for (bool changed = true; changed;) {
            changed = false;
            rounds = rounds + 1;
            for (int b = static_cast<int>(blocks.size()) - 1; b >= 0; --b) {
                Blk &blk = blocks[b];
                Live live;
                pads(b, live);
                blk.out = live;
                live.step(kills[b]);
                live.join(gens[b]);
                if (live != blk.in) {
                    blk.in = live;
                    changed = true;
                }
            }
        }
    }
};

int main() {
    Flow<int> f;
    f.rounds = 0;
    f.blocks.resize(3);
    f.kills.resize(3);
    f.gens.resize(3);
    f.blocks[0].succs.push_back(1);
    f.blocks[1].succs.push_back(2);
    f.blocks[1].succs.push_back(0);
    f.gens[2].bits = 12;
    f.gens[0].bits = 1;
    f.kills[1].bits = 4;
    f.solve();
    Flow<long> g;
    g.rounds = 7;
    g.blocks.resize(1);
    g.kills.resize(1);
    g.gens.resize(1);
    g.gens[0].bits = 2;
    g.solve();
    std::printf("%u %u %u %u %d %ld\n", f.blocks[0].in.bits, f.blocks[1].in.bits, f.blocks[0].out.bits, f.blocks[1].out.bits, f.rounds, g.rounds);
}
