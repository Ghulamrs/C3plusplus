#include <cstdio>
#include <unordered_map>
#include <utility>
#include <vector>

struct Id { unsigned v; Id() : v(0) {} explicit Id(unsigned x) : v(x) {} };
struct Keys { unsigned first, second; };
struct Out { std::vector<std::pair<int, Id> > pairs; };

struct Table {
    std::unordered_map<unsigned, Id> ids;
    template <class R> void copy(const R &r, Out &o) const;
};

template <class R> void Table::copy(const R &r, Out &o) const {
    for (unsigned k = r.first; k <= r.second; k++) {
        const std::unordered_map<unsigned, Id>::const_iterator t = ids.find(k);
        o.pairs.push_back(std::make_pair(static_cast<int>(k), t != ids.end() ? t->second : Id()));
    }
}

int main() {
    Table u;
    u.ids[5] = Id(50);
    Keys r = { 5, 6 };
    Out o;
    u.copy(r, o);
    std::printf("%d %u %d %u\n", o.pairs[0].first, o.pairs[0].second.v, o.pairs[1].first, o.pairs[1].second.v);
    return 0;
}
