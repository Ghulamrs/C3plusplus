#include <cstdio>
#include <utility>
int cc = 0, tc = 0, ic = 0;
struct Any { int v; Any(int x) : v(x) { ic++; } Any(const Any &o) : v(o.v) { cc++; } template <class U> Any(const U &u) : v(u.v + 1000) { tc++; } };
struct Has { int v; };
struct Der : Any { Der(int x) : Any(x) {} };
template <class V, class W> struct Node {
    V value; W extra; const V &ref;
    Node(const V &v, const W &w) : value(v), extra(w), ref(value) {}
    Node(V &v, W &w, int) : value(v), extra(w), ref(v) {}
    template <class X> Node(const X &x, const W &w, char) : value(x), extra(w), ref(value) {}
};
template <class V> struct Base { V held; Base(const V &v) : held(v) {} };
template <class V> struct Derived : Base<V> { V again; Derived(const V &v) : Base<V>(v), again(v) {} Derived(const V &v, int) : Base<V>(Base<V>(v)), again(this->held) {} };
int main() {
    Any a(1); const Any ca(2); Has h = {3}; Der d(4);
    Node<Any, int> n1(a, 5), n2(ca, 6), n3(a, n1.extra, 0), n4(h, 7, 'c'), n5(d, 8, 'c'), n6(ca, 9);
    printf("%d %d %d %d %d %d\n", n1.value.v, n2.value.v, n3.value.v, n4.value.v, n5.value.v, n6.value.v);
    printf("%d %d %d\n", cc, tc, ic);
    Derived<Any> d1(ca), d2(a, 0);
    Derived<std::pair<int, Any> > d3(std::pair<int, Any>(1, a));
    printf("%d %d %d %d %d %d\n", d1.held.v, d1.again.v, d2.held.v, d2.again.v, d3.held.second.v, d3.again.first);
    printf("%d\n", tc);
    return 0;
}
