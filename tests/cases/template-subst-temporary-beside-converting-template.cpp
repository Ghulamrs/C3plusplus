// A class temporary beside a candidate whose class a constructor template reaches, `insert(value_type(k, v))` beside
// `insert(const pair<K, V> &)`, as map's insert of a pair<K, V>.
#include <cstdio>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>

template <class A, class B> struct Two {
    A a;
    B b;
    Two(const A &x, const B &y) : a(x), b(y) {}
    template <class U, class W> Two(const Two<U, W> &o) : a(o.a), b(o.b) {}
};
template <class K, class V> struct Shelf {
    typedef Two<const K, V> item;
    K last;
    V sum;
    int calls;
    Shelf() : last(), sum(), calls(0) {}
    int put(const item &e) { return calls += 1, last = e.a, sum += e.b, 1; }
    int put(item &&e) { return calls += 10, last = e.a, sum += e.b, 2; }
    int put(const Two<K, V> &e) { return put(item(e.a, e.b)); }
};

int main() {
    Shelf<int, double> s;
    const int r = s.put(Two<int, double>(4, 1.5));
    Shelf<long long, int> t;
    const Two<const long long, int> c(7, 3);
    const int q = t.put(c) + t.put(Two<long long, int>(9, 2));
    std::map<int, std::string> m;
    m.insert(std::pair<int, std::string>(1, "a"));
    m.insert(std::make_pair(2, std::string("b")));
    std::unordered_map<std::string, int> u;
    u.insert(std::pair<std::string, int>("x", 3));
    std::printf("%d %d %.1f %d %lld %d %d\n", r, s.calls, s.sum, q, t.last, t.sum, t.calls);
    std::printf("%d %s %s %d\n", static_cast<int>(m.size()), m[1].c_str(), m[2].c_str(), u["x"]);
    return 0;
}
