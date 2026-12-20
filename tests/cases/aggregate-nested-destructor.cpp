// [dcl.init.aggr]: a nested struct whose members have destructors, given braces, reached by brace elision or
// left past the list, is built member by member; [except.ctor]/2: a later member's throw destroys what was built.
#include <cstdio>
#include <string>
int made, gone;
struct D { D() { made++; } D(int) { made++; } ~D() { gone++; } };
struct O { int k; std::string t; D d; };
struct P { int k = 4; std::string t = "q"; };
struct Th { Th(int) { throw 1; } };
struct I { int x; O a; O b; };
struct J { std::string m; P p[2]; O o; int z = 2; };
struct K { O a; O b; Th t; };
int main() {
    {
        I i{ 1, { 5, "e", 7 }, 8, "f" };
        J j{ "j" };
        std::printf("%d %d [%s] %d [%s] | %s %d [%s%s] %d [%s] %d\n", i.x, i.a.k, i.a.t.c_str(), i.b.k, i.b.t.c_str(),
                    j.m.c_str(), j.p[1].k, j.p[0].t.c_str(), j.p[1].t.c_str(), j.o.k, j.o.t.c_str(), j.z);
    }
    std::printf("%d %d\n", made, gone);
    try { K k{ { 1, "a", 2 }, { 3 }, 9 }; } catch (int) { std::printf("caught "); }
    std::printf("%d %d\n", made, gone);
    return 0;
}
