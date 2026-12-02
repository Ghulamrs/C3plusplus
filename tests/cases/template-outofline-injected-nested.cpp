// A nested class's member defined out of line names the enclosing class template by its injected name,
// [temp.local]/1: `const Box &` after `Box<T>::Peek::look(` is Box<T>.
extern "C" int printf(const char *, ...);

template <class T> class Box {
public:
    explicit Box(T v);
    struct Peek {
        T look(const Box &b) const;
        bool same(const Box *p, const Box &q) const;
    };
private:
    T a;
};

template <class T> Box<T>::Box(T v) : a(v) {}
template <class T> T Box<T>::Peek::look(const Box &b) const { return b.a; }
template <class T> bool Box<T>::Peek::same(const Box *p, const Box &q) const { return p->a == q.a; }

int main() {
    Box<int> p(3), q(4);
    Box<int>::Peek k;
    printf("%d %d %d\n", k.look(p), k.look(q), k.same(&p, p) ? 1 : 0);
    Box<double> d(0.5);
    Box<double>::Peek e;
    printf("%g %d\n", e.look(d), e.same(&d, d) ? 1 : 0);
    return 0;
}
