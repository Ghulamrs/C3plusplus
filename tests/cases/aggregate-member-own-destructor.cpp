// [except.ctor]/2: a member class with its own destructor, made from a braced list, is destroyed by that destructor
// when a later member throws - whether its members have constructors, temporaries outlive them, or it has none.
#include <cstdio>
struct M { int v; M(int x) : v(x) { std::printf("M%d ", v); } ~M() { std::printf("~M%d ", v); } };
struct N { int v; N(int x) : v(x) { std::printf("N%d ", v); } ~N() { std::printf("~N%d ", v); } operator int() const { return v; } };
struct Bad { Bad(int x) { if (x) throw x; } };
struct A { M m; ~A() { std::printf("~A "); } };
struct B { int a; ~B() { std::printf("~B "); } };
struct C { int a; M m; ~C() { std::printf("~C "); } };
struct D { M m; int a; ~D() { std::printf("~D "); } };
struct E { M m; M n; ~E() { std::printf("~E "); } };
struct OA { A x; Bad bad; };
struct OB { B x; Bad bad; };
struct OC { C x; Bad bad; };
struct OD { D x; Bad bad; };
struct OE { E x; Bad bad; };
struct OF { int k; B x; Bad bad; };
struct OK { A x; B y; int z; };
int main(int argc, char **) {
    try { OA o = { { M(1) }, argc }; } catch (int) { std::printf("c | "); }
    try { OB o = { { 2 }, argc }; } catch (int) { std::printf("c | "); }
    try { OC o = { { 0, M(3) }, argc }; } catch (int) { std::printf("c | "); }
    try { OD o = { { M(4), 0 }, argc }; } catch (int) { std::printf("c | "); }
    try { OE o = { { M(5), M(6) }, argc }; } catch (int) { std::printf("c | "); }
    try { OF o = { 1, { 7 }, argc }; } catch (int) { std::printf("c | "); }
    try { OA o = { { M(N(11)) }, argc }; } catch (int) { std::printf("c | "); }
    try { OE o = { { M(N(12)), M(13) }, argc }; } catch (int) { std::printf("c | "); }
    try { OF o = { N(14), { 15 }, argc }; } catch (int) { std::printf("c | "); }
    { OK o = { { M(8) }, { 9 }, 10 }; std::printf("ok%d ", o.y.a + o.z); }
    std::printf("\n");
    return 0;
}
