#include <cstdio>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
struct Node { unsigned v; std::string name; Node *self; int arr[2]; };
struct Deep { std::pair<int, std::pair<Node, long> > p; Node n; const Node *cp; };
struct Id { unsigned v; Id() : v(0) {} explicit Id(unsigned x) : v(x) {} };
static void bump(unsigned &r) { r += 7; }
static unsigned rd(const unsigned &r) { return r * 2; }
static int len(const std::string &s) { return (int)s.size(); }
static void grow(std::string &s) { s += "+"; }
static long take(std::string s) { return (long)s.size() * 100; }
struct Table {
    std::unordered_map<unsigned, Id> ids; std::map<std::string, int> names; mutable Deep keep;
    template <class R> unsigned look(const R &r) const {
        std::pair<int, Node> d; d.first = 0; d.second.v = r.key; d.second.name = "nm";
        const std::unordered_map<unsigned, Id>::const_iterator t = ids.find(d.second.v);
        bump(d.second.v); unsigned a = rd(d.second.v); grow(d.second.name);
        Deep e; e.p.second.first.v = r.key; e.p.second.first.name = "deep"; e.n.v = 1; e.n.self = &e.n; e.cp = &e.n; e.p.second.second = 9;
        bump(e.p.second.first.v); grow(e.p.second.first.name); bump(e.n.self->v); bump(e.n.self->self->v);
        std::map<std::string, int>::const_iterator n = names.find(e.p.second.first.name), n2 = names.find(d.second.name);
        e.n.arr[1] = 3; unsigned arr = rd(static_cast<const Node &>(e.n).v) + (unsigned)e.n.arr[1];
        keep.p.second.first.v = r.key; bump(keep.p.second.first.v);
        std::vector<unsigned> vs; vs.push_back(d.second.v); vs.push_back(e.p.second.first.v); vs.push_back(e.cp->v); vs.push_back(keep.p.second.first.v);
        return (t != ids.end() ? t->second.v : 0) + a * 100 + (n != names.end() ? n->second : 0) * 10000 + (n2 != names.end() ? n2->second : 0) * 100000 + len(d.second.name) * 1000000 + (unsigned)take(e.p.second.first.name) + arr + vs[0] + vs[1] + vs[2] + vs[3];
    }
};
struct Key { unsigned key; };
int main() {
    Table u; u.ids[5] = Id(50); u.names["deep+"] = 3; u.names["nm+"] = 2;
    Key a = { 5 }, b = { 7 };
    unsigned ra = u.look(a), rb = u.look(b);
    std::printf("%u %u %u\n", ra, rb, u.keep.p.second.first.v);
    return 0;
}
