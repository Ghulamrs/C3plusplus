#include <vector>
#include <cstdio>
#include <map>
template <class E> struct G {
    E n;
    G() : n(0) {}
    template <class F> void build(const std::vector<int> &s, F f) {
        struct Throw { int call; int pad; };
        std::vector<Throw> throws;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) { Throw t; t.call = k; t.pad = s.at(k); if (f(s[k])) throws.push_back(t); }
        for (const Throw &t : throws) n += t.call + t.pad;
        for (Throw &t : throws) t.pad = 0;
        for (const Throw &t : throws) n += t.pad;
        n += (E)throws.size() * 1000;
    }
    template <class F> void wide(const std::vector<double> &s, F f) {
        struct Item { double v; E e; long long id; char c; };
        std::vector<Item> items; std::map<int, Item> byId;
        for (unsigned k = 0; k < s.size(); ++k) { Item it; it.v = s[k]; it.e = (E)f(k); it.id = k; it.c = 'a'; items.push_back(it); byId[(int)k * 2] = it; }
        items.insert(items.begin(), items.back()); items.erase(items.begin() + 1);
        for (const Item &it : items) n += (E)(it.v * 2) + it.e + (E)it.id;
        for (const std::pair<const int, Item> &kv : byId) n += kv.first + kv.second.c;
    }
    template <class U> int two(U u) {
        struct A { U v; }; struct B { int w; };
        std::vector<A> as(3); std::vector<B> bs(2); int r = 0;
        for (A &a : as) a.v = u; for (B &b : bs) b.w = (int)sizeof(A);
        for (const A &a : as) r += (int)a.v; for (const B &b : bs) r += b.w * 100;
        return r;
    }
};
int main() {
    G<int> g; G<double> d; G<long long> l;
    std::vector<int> v{1, 2, 3, 4, 6}; std::vector<double> w{0.5, 1.5, 2.5};
    g.build(v, [](int x) { return x % 2 == 0; }); d.build(v, [](int x) { return x > 1; }); l.build(v, [](int) { return true; });
    g.wide(w, [](unsigned k) { return k * 3; }); d.wide(w, [](unsigned k) { return k + 0.25; });
    printf("%d %g %lld %d %d %d\n", g.n, d.n, l.n, g.two('a'), d.two(2.5), l.two(7LL));
    return 0;
}
