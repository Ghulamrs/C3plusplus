#include <cstdio>
#include <map>
#include <vector>
int ctors = 0, copies = 0, moves = 0, dtors = 0;
struct Key {
    int v;
    Key(int x = 0) : v(x) { ++ctors; }
    Key(const Key &o) : v(o.v) { ++copies; }
    Key(Key &&o) : v(o.v) { ++moves; }
    ~Key() { ++dtors; }
    bool operator<(const Key &o) const { return v < o.v; }
};
struct Entry { Key label; int raw; };
template <class E> struct Flow {
    int total = 0;
    template <class Fn> void byMember(const std::vector<E> &s, Fn f) {
        std::map<Key, int> at;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            at[e.label] = k;
        }
        total += static_cast<int>(at.size()) + f(1);
    }
    template <class Fn> void byConv(const std::vector<E> &s, Fn f) {
        std::map<Key, int> at;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            at[e.raw] = k;
        }
        total += static_cast<int>(at.size()) * 10 + f(1);
    }
    template <class Fn> void byTemp(const std::vector<E> &s, Fn f) {
        std::map<Key, int> at;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            at[Key(e.label)] = k;
        }
        total += static_cast<int>(at.size()) * 100 + f(1);
    }
};
struct One { int operator()(int x) const { return x; } };
int main() {
    {
        std::vector<Entry> v(3);
        v[0].label.v = 1; v[1].label.v = 2; v[2].label.v = 1;
        v[0].raw = 4; v[1].raw = 4; v[2].raw = 6;
        ctors = copies = moves = dtors = 0;
        Flow<Entry> fl;
        fl.byMember(v, One()); std::printf("%d ctors=%d copies+moves=%d dtors=%d\n", fl.total, ctors, copies + moves, dtors);
        fl.byConv(v, One()); std::printf("%d ctors=%d copies+moves=%d dtors=%d\n", fl.total, ctors, copies + moves, dtors);
        fl.byTemp(v, One()); std::printf("%d ctors=%d copies+moves=%d dtors=%d\n", fl.total, ctors, copies + moves, dtors);
    }
    std::printf("live=%d\n", ctors + copies + moves - dtors);
    return 0;
}
