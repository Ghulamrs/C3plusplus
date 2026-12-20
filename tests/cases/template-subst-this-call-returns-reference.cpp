// A member call through `this` returning an lvalue reference: returned as the body's own reference (string's `erase(pos)`),
// destroyed by name (deque's `back().~T()`), discarded, or a scalar's lvalue written through.
#include <deque>
#include <stdio.h>
#include <string>

template <class T> struct Ring {
    T items[4];
    int at = 0, n = 0;
    T &slot(int k) { return items[k & 3]; }
    int &used() { return n; }
    T &push(const T &v) { slot(at) = v; at++; used() += 1; return slot(at - 1); }
    Ring &skip() { at++; return *this; }
    Ring &twice() { skip(); return skip(); }
};

int main() {
    std::string s = "hello, world";
    s.erase(5);
    std::deque<std::string> d;
    for (int i = 0; i < 9; i++) d.push_back(std::string(i + 1, 'x'));
    d.pop_back();
    d.pop_back();
    std::deque<int> e;
    for (int i = 0; i < 9; i++) e.push_back(i);
    e.pop_back();
    Ring<long> r;
    r.push(5) += 2;
    r.twice().push(9);
    Ring<std::string> q;
    q.push("a").append("b");
    printf("%s %d %s %d %d %ld %ld %d %d %s\n", s.c_str(), (int)d.size(), d.back().c_str(), (int)e.size(), e.back(), r.items[0], r.items[3], r.n, r.at, q.items[0].c_str());
    return 0;
}
