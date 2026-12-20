#include <cstdio>
#include <map>
#include <string>
#include <vector>
struct Effects { int reads; std::string note; };
struct Bag {
    std::vector<Effects> v;
    Effects &operator[](std::size_t k) { return v[k]; }
    const Effects &operator[](std::size_t k) const { return v[k]; }
    Effects &at(int k) { return v[k]; }
};
template <class E> struct Flow {
    std::vector<Effects> effects;
    std::map<int, Effects> byKey;
    Bag bag;
    Effects arr[4];
    Effects *ptr;
    template <class Fn> void build(const std::vector<E> &s, Fn effectsOf) {
        effects.resize(s.size());
        bag.v.resize(s.size());
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            effects[k] = effectsOf(e.v);
            byKey[k * 2] = effectsOf(e.v + 1);
            bag[k] = effectsOf(e.v + 2);
            arr[k] = effectsOf(e.v + 3);
        }
    }
    template <class Fn> void others(const std::vector<E> &s, Fn effectsOf) {
        ptr = &arr[3];
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            effects.back() = effectsOf(e.v + 4);
            effects.at(0) = effectsOf(e.v + 5);
            bag.at(1) = effectsOf(e.v + 6);
            *ptr = effectsOf(e.v + 7);
            (effects[1]) = effectsOf(e.v + 8);
        }
    }
};
struct Entry { int v; };
struct Weigh { Effects operator()(int v) const { Effects f = { v, std::string(v, 'n') }; return f; } };
int main() {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 3;
    Flow<Entry> fl;
    fl.build(v, Weigh());
    fl.others(v, Weigh());
    long long t = 0;
    for (std::size_t q = 0; q < fl.effects.size(); ++q) t = t * 7 + fl.effects[q].reads + fl.effects[q].note.size() + fl.bag[q].reads + fl.arr[q].note.size();
    for (std::map<int, Effects>::iterator it = fl.byKey.begin(); it != fl.byKey.end(); ++it) t = t * 3 + it->first + it->second.note.size();
    std::printf("%lld %d\n", t, fl.arr[3].reads);
    return 0;
}
