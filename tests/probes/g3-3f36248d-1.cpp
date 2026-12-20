#include <cstdio>
#include <algorithm>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
struct Id { unsigned v; Id() : v(0) {} explicit Id(unsigned x) : v(x) {} };
struct Keys { unsigned first, second; };
struct Out { std::vector<std::pair<int, Id> > pairs; std::vector<std::pair<std::string, double> > named; std::vector<long long> nums; std::vector<std::string> strs; std::map<int, Id> byKey; };
template <class T> T pick(bool c, T a, T b) { return c ? a : b; }
template <class A, class B> A firstOf(const std::pair<A, B> &p) { return p.first; }
struct Table {
    std::unordered_map<unsigned, Id> ids; std::vector<int> order; std::string label;
    template <class R> void copy(const R &r, Out &o) const {
        for (unsigned k = r.first; k <= r.second; k++) {
            const std::unordered_map<unsigned, Id>::const_iterator t = ids.find(k);
            o.pairs.push_back(std::make_pair(static_cast<int>(k), t != ids.end() ? t->second : Id()));
            o.named.push_back(std::make_pair(t != ids.end() ? label : std::string("none"), t != ids.end() ? t->second.v * 0.5 : -1.0));
            o.nums.push_back(std::max(static_cast<long long>(k) * 1000, static_cast<long long>(order.size())));
            o.nums.push_back(std::min(order.empty() ? 0 : order[0], order.empty() ? 0 : order.back()));
            o.strs.push_back(pick(t != ids.end(), label, label + "?"));
            o.byKey.insert(std::make_pair(firstOf(std::make_pair(static_cast<int>(k) * 2, 0)), t != ids.end() ? t->second : Id(k + 100)));
        }
        std::swap(o.nums[0], o.nums[1]);
        o.nums.push_back(std::abs(static_cast<int>(o.nums.size()) - 10) + std::max(1, 2));
    }
};
int main() {
    Table u; u.ids[5] = Id(50); u.order.push_back(9); u.order.push_back(4); u.label = "lab";
    Keys r = { 5, 6 }; Out o; u.copy(r, o);
    std::printf("%d %u %d %u | %s %g %s %g | %lld %lld %lld %lld %lld | %s %s | %u %u %d\n", o.pairs[0].first, o.pairs[0].second.v, o.pairs[1].first, o.pairs[1].second.v, o.named[0].first.c_str(), o.named[0].second, o.named[1].first.c_str(), o.named[1].second,
        o.nums[0], o.nums[1], o.nums[2], o.nums[3], o.nums[4], o.strs[0].c_str(), o.strs[1].c_str(), o.byKey[10].v, o.byKey[12].v, (int)o.byKey.size());
    return 0;
}
