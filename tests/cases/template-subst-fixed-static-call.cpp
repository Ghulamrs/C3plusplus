#include <cstdio>
#include <vector>
namespace opt {
struct Live {
    unsigned regs = 0;
    bool flags = false;
    static Live everything() { Live l; l.regs = ~0u; l.flags = true; return l; }
    static int bits(unsigned r) { int n = 0; for (; r != 0; r &= r - 1) n++; return n; }
};
template <class E> struct Flow {
    std::vector<Live> out;
    void leave() { Live l = Live::everything(); out.push_back(l); }
    int count(unsigned r) const { return Live::bits(r) + static_cast<int>(sizeof(E)); }
};
}
int main() {
    opt::Flow<char> f;
    f.leave();
    std::printf("%u %d %d\n", f.out[0].regs, (int)f.out[0].flags, f.count(0x15));
}
