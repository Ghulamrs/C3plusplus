// [class.union]/2 and /4, C++11's unrestricted union: a member whose class has its own constructor, copy or
// destructor. The union's constructor builds only the member it names, its destructor destroys none, a throw
// out of its constructor destroys the member built, and placement new and an explicit destructor call switch it.
#include <cstdio>
#include <new>

struct S {
    int v;
    S() : v(5) { std::printf("S()\n"); }
    S(int x) : v(x) { std::printf("S(%d)\n", x); }
    S(const S &o) : v(o.v) { std::printf("S(copy %d)\n", v); }
    ~S() { std::printf("~S %d\n", v); }
};

union U {
    S s;
    int i;
    U() : s() {}
    U(int x) : i(x) {}
    U(const U &o) : s(o.s) {}
    ~U() {}
};

union W { S s; double d; W() : d(1.5) {} ~W() { std::printf("~W\n"); } };

union N { S s; int i = 9; ~N() {} };

union T { S s; int i; T() : s(4) { throw 1; } ~T() {} };

int main() {
    {
        U u;
        std::printf("%d\n", u.s.v);
        U c(u);
        std::printf("%d\n", c.s.v);
        c.s.~S();
        u.s.~S();
        new (&u.s) S(8);
        std::printf("%d\n", u.s.v);
        u.s.~S();
        U k(3);
        std::printf("%d\n", k.i);
    }
    {
        W w;
        std::printf("%g\n", w.d);
    }
    N n;
    std::printf("%d\n", n.i);
    try {
        T t;
    } catch (int e) {
        std::printf("caught %d\n", e);
    }
    return 0;
}
