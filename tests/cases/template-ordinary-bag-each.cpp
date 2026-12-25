// probe: a member template after a nested class; the template names the nested class, is called with two bindings, and a second follows
#include <cstdio>
template <class V>
class Bag {
    struct Node {
        V v;
        Node *next;
        Node(const V &x, Node *n) : v(x), next(n) {}
    };
    Node *head_;
    unsigned n_;

public:
    Bag() : head_(0), n_(0) {}
    ~Bag() {
        while (head_) {
            Node *d = head_;
            head_ = d->next;
            delete d;
        }
    }
    void put(const V &v) {
        head_ = new Node(v, head_);
        ++n_;
    }
    unsigned size() const { return n_; }
    template <class F>
    void each(F &f) const {
        for (Node *e = head_; e; e = e->next)
            f(e->v);
    }
    template <class A>
    A fold(A a) const {
        for (const Node *e = head_; e; e = e->next)
            a = a + static_cast<A>(e->v);
        return a;
    }
};
struct Sum {
    long long s;
    Sum() : s(0) {}
    void operator()(int v) { s += v; }
    void operator()(double v) { s += static_cast<long long>(v * 10); }
};
struct Count {
    int n;
    Count() : n(0) {}
    template <class T>
    void operator()(const T &) { ++n; }
};
int main() {
    Bag<int> a;
    a.put(3), a.put(4), a.put(5);
    Bag<double> b;
    b.put(1.5), b.put(2.25);
    Sum s;
    a.each(s);
    b.each(s);
    Count c;
    a.each(c);
    b.each(c);
    std::printf("%lld %d %u %u\n", s.s, c.n, a.size(), b.size());
    std::printf("%d %.2f %.2f\n", a.fold(0), a.fold(0.5), b.fold(0.0));
    return 0;
}
