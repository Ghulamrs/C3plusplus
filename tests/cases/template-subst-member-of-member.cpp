// `x.v.w`, `t->p->v` and `T(a).w` in a made body, each member found in the class the binding makes of what it is reached through.
extern "C" int printf(const char *, ...);

template <class T> struct Box { T v; T *p; };
template <class T> struct Two { Box<T> a; Two(T t) { a.v = t; a.p = 0; } };
struct Made { int w, v; Made(int a) : w(1), v(a) {} Made(double a) : w(3), v(static_cast<int>(a)) {} };

template <template <class> class C, class T> int deep(const C<C<T> > &x) { return x.v.v; }
template <class T> int via(Two<T> &t) { t.a.p = &t.a.v; t.a.v += 1; return t.a.v * 10 + *t.a.p; }
template <class T> int arrow(Box<Box<T> > *b) { b->p = &b->v; return b->p->v + b->v.v; }
template <class T, class A> int made(A a) { return T(a).w * 10 + static_cast<T>(a).v; }

int main() {
    Box<Box<int> > b;
    b.v.v = 4;
    Two<int> t(5);
    printf("%d %d %d\n", deep(b), via(t), arrow(&b));
    printf("%d %d\n", made<Made>(4), made<Made>(2.5));
    return 0;
}
