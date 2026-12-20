#include <cstdio>
#include <string>
#include <utility>
int cc = 0, tc = 0, mc = 0;
template <class A, class B> struct Two {
    A a; B b;
    Two(const A &x, const B &y) : a(x), b(y) {}
    Two(const Two &o) : a(o.a), b(o.b) { cc++; }
    Two(Two &&o) : a(o.a), b(o.b) { mc++; }
    template <class U, class V> Two(const Two<U, V> &o) : a(o.a), b(o.b) { tc++; }
};
template <class V> struct Node {
    V value; Node *next;
    explicit Node(const V &v) : value(v), next(0) {}
    Node(V &&v, int) : value(std::move(v)), next(0) {}
    template <class W> Node(const W &w, char) : value(w), next(0) {}
    Node(const Node &o) : value(o.value), next(o.next) {}
};
template <class V> struct Pairs {
    std::pair<V, V> both; V single;
    Pairs(const V &x, const std::pair<V, V> &p) : both(p), single(x) {}
    Pairs(const std::pair<const V, V> &p, int) : both(p), single(p.first) {}
};
int main() {
    const Two<const std::string, int> a(std::string("abc"), 4);
    Two<std::string, int> na(std::string("xyz"), 5);
    Two<const char *, short> other("q", 6);
    Node<Two<const std::string, int> > n(a);
    Node<Two<const std::string, int> > m(Two<const std::string, int>(std::string("mv"), 7), 0);
    Node<Two<const std::string, int> > c(na, 'c');
    Node<Two<std::string, long> > c2(other, 'c');
    Node<Two<const std::string, int> > cp(n);
    printf("%s %d %s %d %s %d %s %ld %s\n", n.value.a.c_str(), n.value.b, m.value.a.c_str(), m.value.b, c.value.a.c_str(), c.value.b, c2.value.a.c_str(), c2.value.b, cp.value.a.c_str());
    printf("%d %d %d\n", cc, tc, mc);
    const std::pair<const int, int> kp(1, 2); std::pair<int, int> pp(3, 4);
    Pairs<int> p1(9, pp), p2(kp, 0);
    const std::pair<const double, double> kd(1.5, 2.5);
    Pairs<double> p3(kd, 0);
    printf("%d %d %d %d %d %g %g\n", p1.both.first, p1.single, p2.both.first, p2.both.second, p2.single, p3.both.second, p3.single);
    return 0;
}
