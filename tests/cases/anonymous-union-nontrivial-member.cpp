// [class.union]/2 and /4 in a class, C++11's union-like class: a member of an anonymous union whose class has
// its own constructor, copy or destructor. The class's constructor builds only the variant member it names,
// its destructor destroys none, a throw destroys the one built, and its own copy picks the member to build.
#include <cstdio>
#include <new>
struct S {
    int v;
    S() : v(5) { std::printf("S()\n"); }
    S(int x) : v(x) { std::printf("S(%d)\n", x); }
    S(const S &o) : v(o.v) { std::printf("S(copy %d)\n", v); }
    ~S() { std::printf("~S %d\n", v); }
};
struct A {
    bool on;
    union { S s; int i; };
    A() : on(true), s() {}
    A(int x) : on(false), i(x) {}
    A(const A &o) : on(o.on) { if (on) new (&s) S(o.s); else i = o.i; }
    ~A() { if (on) s.~S(); }
};
struct B { union { S s; double d; }; B() : d(2.5) {} ~B() { std::printf("~B\n"); } };
struct C { int k; union { S s; int i = 6; }; ~C() {} };
struct T { union { S s; int i; }; T() : s(4) { throw 1; } ~T() {} };
int main() {
    {
        A a;
        A b(a);
        A c(3);
        std::printf("%d %d %d\n", a.s.v, b.s.v, c.i);
    }
    {
        B b;
        std::printf("%g\n", b.d);
    }
    C c;
    std::printf("%d\n", c.i);
    try { T t; } catch (int e) { std::printf("caught %d\n", e); }
}
