#include <cstdio>
#include <utility>

struct Facts {
    int lo, hi;
    const char *name;
};

int main() {
    Facts f = { 2, 7, "range" };
    std::pair<const unsigned, Facts> p(3u, static_cast<Facts &&>(f));
    std::pair<const unsigned, Facts> q(4u, Facts());
    std::printf("%u %d %d %s %u %d\n", p.first, p.second.lo, p.second.hi, p.second.name, q.first, q.second.hi);
    return 0;
}
