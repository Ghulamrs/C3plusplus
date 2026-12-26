// dynamic_cast<T *> in a template ([expr.dynamic.cast]): down, across to a class that is not there, up to a base, to the class
// itself, to const, over a dependent operand, in a condition, and in a class template's member.
#include <cstdio>
struct Shape { virtual ~Shape() {} virtual int id() const { return 1; } };
struct Circle : Shape { int r; Circle(int v) : r(v) {} int id() const { return 2; } };
struct Square : Shape { int side; Square(int v) : side(v) {} int id() const { return 3; } };
struct Plain { int k; };
struct More : Plain { int m; };
template <class T> T *as(Shape *s) { return dynamic_cast<T *>(s); }
template <class T> const T *view(const Shape &s) { return dynamic_cast<const T *>(&s); }
template <class T> bool is(const Shape *s) { return dynamic_cast<const T *>(s) != 0; }
template <class To, class From> To *turn(From *f) { return dynamic_cast<To *>(f); }
template <class T> int count(Shape **all, int n) {
    int found = 0;
    for (int i = 0; i < n; i++)
        if (T *t = dynamic_cast<T *>(all[i])) found += t->id();
    return found;
}
template <class T> int same(T x) { return dynamic_cast<T *>(&x) != 0; }
template <class T> struct Finder {
    Shape *held;
    T *get() const { return dynamic_cast<T *>(held); }
};
int main() {
    Circle c(5);
    Square q(7);
    Shape s;
    Shape *all[4] = {&c, &q, &s, &c};
    std::printf("%d %d %d\n", as<Circle>(&c)->r, as<Square>(&c) == 0, as<Circle>(&s) == 0);
    std::printf("%d %d %d\n", view<Square>(q)->side, view<Circle>(q) == 0, view<Shape>(q)->id());
    std::printf("%d %d %d\n", is<Circle>(&c), is<Square>(&c), is<Circle>(0));
    std::printf("%d %d\n", count<Circle>(all, 4), count<Square>(all, 4));
    More m;
    m.k = 9;
    std::printf("%d %d %d\n", turn<Plain>(&m)->k, turn<Shape>(&c)->id(), turn<Square>(&s) == 0);
    std::printf("%d %d\n", same(c), same(m));
    Finder<Circle> f = {&c};
    Finder<Square> g = {&c};
    std::printf("%d %d\n", f.get()->r, g.get() == 0);
    return 0;
}
