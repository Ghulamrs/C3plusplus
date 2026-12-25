// A data member named through its dependent base in a member body, `B<T>::m`, which the definition cannot see: written, stepped,
// its address taken from a pointer member, read in a const member, a mutable one written in it; the class's own `m` hides it.
extern "C" int printf(const char *, ...);

template <class T> struct B { T m; T *p; mutable int seen; };

template <class T> struct D : B<T> {
    T m;
    T base() const { B<T>::seen = B<T>::seen + 1; return B<T>::m; }
    T both() const { return B<T>::m * 2 + m; }
    void write(T t) { B<T>::m = t; m = t + 1; B<T>::p = &m; }
    void step() { ++B<T>::m; B<T>::m += 3; }
};

int main() {
    D<int> a;
    a.seen = 0;
    a.write(3);
    a.step();
    int first = a.base(), second = a.both();
    printf("%d %d %d %d\n", first, second, *a.p, a.seen);
    D<double> b;
    b.seen = 7;
    b.write(1.5);
    b.step();
    double third = b.base(), fourth = b.both();
    printf("%.1f %.1f %.1f %d\n", third, fourth, *b.p, b.seen);
    return 0;
}
