// R5-b, second step: a class template's member function reaching its own members through `this->m` and `(*this).m` -
// public, private and const, a member's member - made from the read under -templates=subst.
extern "C" int printf(const char *, ...);

struct Leaf { int x; double d; };

template <class T> class Cell {
    T v;
    int n;
    Leaf in;
public:
    int shown;
    Cell(T a, int b);
    T get() const { return this->v; }
    int count() const { return (*this).n + this->shown; }
    void bump(int d) { this->n += d; (*this).v = (*this).v + d; this->in.x = this->in.x * d; }
    double inner() const { return this->in.d + (*this).in.x; }
};

template <class T> Cell<T>::Cell(T a, int b) : v(a), n(b), shown(b + 1) { in.x = 3; in.d = 0.25; }

int main() {
    Cell<int> a(5, 7);
    Cell<double> b(1.5, 2);
    printf("%d %d %g %d\n", a.get(), a.count(), b.get(), b.count());
    a.bump(3);
    b.bump(2);
    printf("%d %d %g %g %g\n", a.get(), a.count(), b.get(), a.inner(), b.inner());
    return 0;
}
