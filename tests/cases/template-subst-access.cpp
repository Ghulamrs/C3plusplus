// R5-b: a bound class's private and protected members named through another object, asked of the class being made -
// its own members, a derived template's members for protected, a nested class's members; a friend function as well.
extern "C" int printf(const char *, ...);

template <class T> class Box {
public:
    void set(T v, T w);
    T sum(const Box &o) const;
    void take(const Box &o);
    bool less(const Box *o) const;
    struct Peek { T look(const Box &b) const; };
    friend T peekFriend(const Box &b) { return b.a + b.b; }
protected:
    T b;
private:
    T a;
};

template <class T> void Box<T>::set(T v, T w) { a = v; b = w; }
template <class T> T Box<T>::sum(const Box &o) const { return a + o.a + o.b; }
template <class T> void Box<T>::take(const Box &o) { a = o.a; b = o.b; }
template <class T> bool Box<T>::less(const Box *o) const { return a < o->a; }
template <class T> T Box<T>::Peek::look(const Box &x) const { return x.a * 10 + x.b; }

template <class T> class Bigger : public Box<T> {
public:
    T inner(const Bigger &o) const { return o.b + this->b; }
};

int main() {
    Box<int> p, q;
    p.set(1, 2);
    q.set(30, 40);
    printf("%d %d\n", p.sum(q), q.sum(p));
    p.take(q);
    printf("%d %d %d\n", p.sum(p), p.less(&q) ? 1 : 0, Box<int>::Peek().look(q));
    Box<double> d;
    d.set(0.5, 0.25);
    printf("%g %d\n", peekFriend(d), peekFriend(q));
    Bigger<int> g, h;
    g.set(3, 4);
    h.set(5, 6);
    printf("%d\n", g.inner(h));
    return 0;
}
