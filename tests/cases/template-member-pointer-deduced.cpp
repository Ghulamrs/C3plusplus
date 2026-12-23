// int C::*, C a template parameter: deduced from a pointer to member, a non-class binding no candidate.
extern "C" int printf(const char *, ...);
struct A { int a; int b; double d; int f() { return b; } };
struct B { int z; int b; };
template <class C> int of(int C::*p, C &c) { return c.*p; }
template <class C, class T> T get(T C::*p, const C &c) { return c.*p; }
template <class C> void put(int C::*p, C *c, int v) { c->*p = v; }
template <class C> int none(int C::*) { return 1; }
int none(...) { return 2; }
int main() {
    A a; a.a = 1; a.b = 2; a.d = 2.5;
    B b; b.z = 7; b.b = 8;
    printf("%d %d %d %d\n", of(&A::a, a), of(&A::b, a), of(&B::b, b), of<B>(&B::z, b));
    printf("%d %.1f\n", get(&A::b, a), get(&A::d, a));
    put(&B::z, &b, 70);
    printf("%d %d %d\n", b.z, none(&A::a), none(3));
    return 0;
}
