#include <cstdio>
#include <unordered_map>
#include <utility>

struct Node { unsigned v; };
struct Id { unsigned v; Id() : v(0) {} explicit Id(unsigned x) : v(x) {} };

struct Table {
    std::unordered_map<unsigned, Id> ids;
    template <class R> unsigned look(const R &r) const;
};

template <class R> unsigned Table::look(const R &r) const {
    std::pair<int, Node> d;
    d.first = 0;
    d.second.v = r.key;
    const std::unordered_map<unsigned, Id>::const_iterator t = ids.find(d.second.v);
    return t != ids.end() ? t->second.v : 0;
}

struct Key { unsigned key; };

int main() {
    Table u;
    u.ids[5] = Id(50);
    Key a = { 5 }, b = { 7 };
    std::printf("%u %u\n", u.look(a), u.look(b));
    return 0;
}
