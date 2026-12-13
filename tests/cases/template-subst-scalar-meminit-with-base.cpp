// A scalar member's `: m(x)` in a class template with a base or a vptr (a tree node over its link, a shape with virtuals):
// made from the read, the bases and the vptr built first as the replay builds them.
#include <stdio.h>
#include <set>
#include <map>
#include <string>

struct Link { Link *l = nullptr, *r = nullptr; int h = 0; Link() { h = -1; } };
template <class V> struct Node : Link {
    V value;
    explicit Node(const V &v) : value(v) { h = 1; }
};
struct Shape { virtual ~Shape() {} virtual int area() const = 0; };
template <class T> struct Sq : Shape {
    T side;
    int tag;
    Sq(T s, int t) : side(s), tag(t) {}
    int area() const { return (int)(side * side) + tag; }
};
struct Named : Link { std::string n; Named() : n("x") {} };
template <class T> struct Holder : Named {
    T v;
    Holder(T x) : v(x) {}
};

struct Tag { int k; Tag() : k(5) {} };
template <class T> struct Both : Link, Tag {
    T w;
    Both(T x) : w(x) {}
};
template <class T> struct Own {
    T q;
    Own(T x) : q(x) {}
    virtual T get() const { return q; }
};

int main() {
    Node<int> a(4);
    Node<const char *> b("hi");
    Sq<int> s(3, 1);
    Sq<double> d(1.5, 2);
    const Shape &sh = d;
    Holder<long> h(9);
    std::set<const char *> st;
    st.insert("q");
    std::map<int, int> mp;
    mp[1] = 2;
    printf("%d %d %s %d %d %d %ld %s %d %d\n", a.value, a.h, b.value, b.h, s.area(), sh.area(), h.v, h.n.c_str(), h.h, (int)st.size() + mp[1]);
    Both<short> bo(6);
    Own<int> ow(8);
    const Own<int> &ro = ow;
    printf("%d %d %d %d\n", bo.w, bo.k, bo.h, ro.get());
    return 0;
}
