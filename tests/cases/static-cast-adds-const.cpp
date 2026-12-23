// `static_cast<const D &>(d)` is a const lvalue: the const member and overload are chosen, of a class, a template and a pointer.
extern "C" int printf(const char *, ...);
struct D { int f() { return 1; } int f() const { return 2; } int operator[](int) { return 3; } int operator[](int) const { return 4; } D *me() { return this; } };
template <class T> struct G { int f() { return 5; } int f() const { return 6; } int both() { return static_cast<const G &>(*this).f() * 10 + f(); } };
const D &same(const D &d) { return d; }
int main() {
    D d; G<char> g; D *p = &d;
    int a = static_cast<const D &>(d).f(), b = const_cast<const D &>(d).f(), c = ((const D &)d).f(), e = same(d).f();
    printf("%d %d %d %d\n", a, b, c, e);
    a = static_cast<const D *>(p)->f(), b = (*static_cast<const D *>(p)).f(), c = static_cast<const D &>(d)[0], e = d[0];
    printf("%d %d %d %d\n", a, b, c, e);
    a = static_cast<const G<char> &>(g).f(), b = g.both(), c = static_cast<const D &&>(d).f(), e = static_cast<const D &>(*p).f();
    printf("%d %d %d %d\n", a, b, c, e);
    const D &r = static_cast<const D &>(d); e = r.f(); a = const_cast<D &>(r).f(); printf("%d %d\n", e, a);
    return 0;
}
