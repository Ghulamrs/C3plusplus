// A static_cast that adds const on its way to a base or a derived class, and over a scalar: the const overload is chosen.
extern "C" int printf(const char *, ...);
struct B { int v; int g() { return 1; } int g() const { return 2; } };
struct A0 { int a; };
struct D : A0, B { int g() { return 3; } int g() const { return 4; } };
int o(int &) { return 5; } int o(const int &) { return 6; }
int o(B &) { return 7; } int o(const B &) { return 8; }
template <class T> const T &as_const(T &t) { return static_cast<const T &>(t); }
template <class T> int pick(T &t) { return static_cast<const T &>(t).g(); }
int main() {
    D d = D(); B &b = d; int i = 0;
    int r1 = static_cast<const B &>(d).g(), r2 = static_cast<const D &>(b).g(), r3 = static_cast<D &>(b).g(), r4 = ((const B &)d).g();
    printf("%d %d %d %d\n", r1, r2, r3, r4);
    r1 = o(static_cast<const int &>(i)), r2 = o(i), r3 = o((const int &)i), r4 = o(static_cast<const B &>(d));
    printf("%d %d %d %d\n", r1, r2, r3, r4);
    r1 = as_const(d).g(), r2 = pick(d), r3 = d.g(), r4 = o(static_cast<const D &>(d));
    printf("%d %d %d %d\n", r1, r2, r3, r4);
    static_cast<B &>(d).v = 9; r1 = static_cast<const B &>(d).v; printf("%d %d\n", r1, d.v);
    return 0;
}
