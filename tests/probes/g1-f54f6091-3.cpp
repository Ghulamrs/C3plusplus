#include <algorithm>
#include <cstdio>
#include <iterator>
#include <vector>
template <class T> struct Wrap { T v; };
template <class T> Wrap<T> wrap(const T &x) { Wrap<T> w = { x }; return w; }
template <class It> It nextOf(It i) { return ++i; }
template <class E> struct Flow {
    long long total = 0;
    std::vector<int> held;
    template <class Fn> void build(const std::vector<E> &s, Fn f) {
        held.assign(6, 2);
        held[1] = 5; held[4] = 8;
        held.erase(nextOf(held.begin()));
        held.erase(std::remove(held.begin(), held.end(), 8), held.end());
        held.insert(nextOf(nextOf(held.begin())), 77);
        total += std::distance(held.begin(), std::find(held.begin(), held.end(), 77));
        total += (std::find(held.begin(), held.end(), 77) - held.begin()) * 10;
        total += *std::find(held.begin(), held.end(), 77) * 100;
        total += wrap(4).v * 100000 + static_cast<int>(wrap(2.5).v * 2) * 1000000;
        total += static_cast<long long>(held.size()) * 10000000LL + static_cast<int>(s.size()) + f(1);
    }
    void plain(const std::vector<E> &s) {
        held.erase(std::remove(held.begin(), held.end(), 2), held.end());
        total += static_cast<long long>(held.size()) + static_cast<long long>(s.size());
    }
};
template <class E> long long freeFn(const std::vector<E> &s) {
    std::vector<long long> w(5, 3);
    w[2] = 9;
    w.erase(std::remove(w.begin(), w.end(), 3LL), w.end());
    w.push_back(std::max(4LL, 6LL));
    return static_cast<long long>(w.size()) * 100 + w[0] + w[1] + static_cast<long long>(s.size());
}
struct Entry { int v; };
struct One { int operator()(int x) const { return x; } };
int main() {
    std::vector<Entry> v(3);
    Flow<Entry> fl;
    fl.build(v, One());
    fl.plain(v);
    std::printf("%lld %lld\n", fl.total, freeFn(v));
    return 0;
}
