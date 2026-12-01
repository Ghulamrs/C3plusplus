// A class template's member defined out of line names its class by the injected name in its parameters,
// [basic.lookup.unqual]/8 and [temp.local]/1: `const Box &` after `Box<T>::sum(` is Box<T>.
extern "C" int printf(const char *, ...);

template <class T> class Box {
public:
    explicit Box(T v);
    T sum(const Box &o) const;
    Box twice() const;
    bool same(const Box *o) const;
private:
    T a;
};

template <class T> Box<T>::Box(T v) : a(v) {}
template <class T> T Box<T>::sum(const Box &o) const { return a + o.a; }
template <class T> Box<T> Box<T>::twice() const { return Box(a + a); }
template <class T> bool Box<T>::same(const Box *o) const { return a == o->a; }

int main() {
    Box<int> p(3), q(4);
    printf("%d %d %d\n", p.sum(q), p.twice().sum(q), p.same(&q) ? 1 : 0);
    Box<double> d(0.5);
    printf("%g\n", d.sum(d));
    return 0;
}
