// A class template's data member naming a class template-id over the parameters under a pointer alone (`Tree<Pair<V, K> > *back_`):
// the made class's member takes the id under the binding, not the read's own type, which failed the unit's trial under
// -templates=subst and compiled it whole in the default mode, unsaid. A pointer to a pointer, an array of them, a reference, a
// const pointer, a function's parameter; two classes naming each other by data members and by signatures. .expected is clang's.
extern "C" int printf(const char *, ...);

template <class A, class B> struct Pair {
    A a;
    B b;
};
template <class E> struct Tree {
    E top;
    int n;
    int key() const { return n * 10; }
};
template <class K, class V> struct Map {
    Tree<Pair<K, V> > tree_;
    Tree<Pair<V, K> > *back_;
    int sum() const { return tree_.key() + back_->key(); }
    int out() const;
};
template <class K, class V> int Map<K, V>::out() const { return back_->n + tree_.n; }

template <class T> struct One {
    Tree<T> *p;
    int k;
};
template <class T> struct Two {
    Tree<T *> *p[2];
    Tree<T *> **q;
    int k() const { return p[1]->key(); }
};

template <class T> struct Right;
template <class T> struct Left {
    Right<T> *b;
    int v;
    int get() const { return b->w + v; }
};
template <class T> struct Right {
    Left<T> *a;
    int w;
    int back() const { return a->v; }
};
template <class T> struct Never;
template <class T> struct Holds {
    Never<T> *never;
    int z;
};
template <class T> struct Views {
    const Left<T> &r;
    Right<T> *const c;
    int (*f)(Left<T> *);
    Views(Left<T> &x, Right<T> *y, int (*g)(Left<T> *)) : r(x), c(y), f(g) {}
    int all() const { return r.v * 100 + c->w; }
};
int take(Left<int> *a) { return a->v + 40; }

template <class T> struct There;
template <class T> struct Here {
    int v;
    There<T> *of(There<T> *q) { return q; }
};
template <class T> struct There {
    int w;
    Here<T> *back(Here<T> *q) { return q; }
};

int main() {
    Map<int, char> m;
    Tree<Pair<char, int> > t;
    t.n = 7;
    m.tree_.n = 1;
    m.back_ = &t;
    printf("%d %d %d\n", m.sum(), m.back_->n, m.out());
    Tree<int> i;
    i.n = 3;
    One<int> o;
    o.p = &i;
    o.k = 4;
    Tree<int *> u;
    u.n = 5;
    Two<int> w;
    w.p[0] = 0;
    w.p[1] = &u;
    w.q = &w.p[1];
    printf("%d %d %d\n", o.p->key() + o.k, w.k(), (*w.q)->n);
    Left<int> a;
    Right<int> b;
    a.v = 1;
    b.w = 2;
    a.b = &b;
    b.a = &a;
    Holds<int> h;
    h.never = 0;
    h.z = 9;
    Views<int> s(a, &b, take);
    printf("%d %d %d %d %d %d\n", a.get(), b.back(), h.z, h.never == 0, s.all(), s.f(&a));
    Here<int> x;
    There<int> y;
    x.v = 6;
    y.w = 8;
    printf("%d %d\n", x.of(&y)->w, y.back(&x)->v);
    return 0;
}
