#include <cstdio>
#include <memory>
static int ca, ma, setI, setD;
struct Group {
    int n;
    Group(int k) : n(k) {}
    void set(int k) { setI++; n = k; }
    void set(double d) { setD++; n = (int)(d * 100); }
    int get() const { return n; }
    Group twice() const { return Group(n * 2); }
    static int cap() { return 77; }
    virtual int tag() const { return 1; }
    virtual ~Group() {}
};
struct Sub : Group { Sub(int k) : Group(k) {} int tag() const { return 2; } };
struct Ptr { Group *p; Group *operator->() { ma++; return p; } const Group *operator->() const { ca++; return p; } };
struct Wrap { Ptr in; Ptr &operator->() { return in; } };
static Ptr global;
template <class T> int reset(T k, const Ptr &cq) {
    Group h(1); Sub s(5);
    Ptr q = { &h };
    q->set(k);
    int r = h.n;
    q->set(static_cast<int>(k) + 1);
    r += q->n * 10 + q->get() * 100 + cq->get() * 1000 + cq->n;
    Wrap w = { { &s } };
    w->set(k);
    r += w->tag() * 10000 + w->n + q->twice().n + q->cap();
    global.p = &s;
    global->set(3);
    std::unique_ptr<Group> u(new Sub(9));
    u->set(k);
    r += u->tag() * 100000 + u->get() + global->n;
    return r;
}
int main() {
    Group g(4);
    Ptr cq = { &g };
    int a = reset(8L, cq), b = reset(0.5, cq);
    std::printf("%d %d c%d m%d i%d d%d\n", a, b, ca, ma, setI, setD);
    return 0;
}
