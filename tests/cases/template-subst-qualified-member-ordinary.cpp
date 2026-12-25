// A data member named through its class in a member body: `B<T>::m` of a dependent base, `C::nb` of an ordinary one the
// definition cannot see, `D<T>::m` of its own hiding the base's; written, stepped, read in a const member, a mutable one in it.
extern "C" int printf(const char *, ...);

struct Left { int pad; short tag; };
struct C { int nb; mutable int seen; };
template <class T> struct B : C { T m; T *p; };

template <class T> struct D : B<T>, Left {
    T m;
    int count() const { C::seen = C::seen + 1; return C::nb * 10 + C::seen; }
    T base() const { return B<T>::m; }
    T own() const { return D<T>::m; }
    void write(T t) { B<T>::m = t; D<T>::m = t + 1; C::nb += 2; Left::tag = 5; B<T>::p = &m; }
    void step() { ++B<T>::m; C::nb--; }
};

int main() {
    D<int> a;
    a.nb = 1, a.seen = 0;
    a.write(3);
    a.step();
    int first = a.count(), second = a.count();
    printf("%d %d %d %d %d %d\n", first, second, a.base(), a.own(), *a.p, a.tag);
    D<double> b;
    b.nb = 4, b.seen = 7;
    b.write(1.5);
    b.step();
    first = b.count(), second = b.count();
    printf("%d %d %.1f %.1f %.1f %d\n", first, second, b.base(), b.own(), *b.p, b.tag);
    return 0;
}
