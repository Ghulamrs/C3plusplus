// R5-b: a bound class's private and protected members named through another object, asked of the class being made -
// its own members, a derived template's members for protected; a friend function as well (replayed, in its class).
extern "C" int printf(const char *, ...);

template <class T> class Box {
public:
    void set(T v, T w) { a = v; b = w; }
    T sum(const Box &o) const { return a + o.a + o.b; }
    void take(const Box &o) { a = o.a; b = o.b; }
    bool less(const Box *o) const { return a < o->a; }
    friend T peekFriend(const Box &x) { return x.a + x.b; }
protected:
    T b;
private:
    T a;
};

template <class T> class Bigger : public Box<T> {
public:
    T inner(const Bigger &o) const { return o.b * 2; }
};

int main() {
    Box<int> p, q;
    p.set(1, 2);
    q.set(30, 40);
    printf("%d %d\n", p.sum(q), q.sum(p));
    p.take(q);
    printf("%d %d\n", p.sum(p), p.less(&q) ? 1 : 0);
    Box<double> d;
    d.set(0.5, 0.25);
    printf("%g %d\n", peekFriend(d), peekFriend(q));
    Bigger<int> g, h;
    g.set(3, 4);
    h.set(5, 6);
    printf("%d\n", g.inner(h));
    return 0;
}
