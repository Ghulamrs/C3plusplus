// [dcl.init.aggr]/11: a member given an object of its own class is copy-initialised from it - by the implicit copy
// or move constructor where copying it is more than its bytes; [except.ctor]/2: a later member's throw destroys it.
#include <cstdio>
#include <string>
#include <utility>
int gone;
struct D { ~D() { gone++; } };
struct O { int k; std::string t; D d; };
struct Th { Th(int) { throw 1; } };
O mk() { return O{ 2, "u" }; }
struct I { std::string m; O a; int z = 1; };
struct K { O a; Th t; };
I two(const char *m, O a) { return I{ m, a }; }
int main() {
    {
        O o{ 1, "t" };
        I i{ "a", o };
        I j{ "b", mk() };
        I k{ "c", std::move(o) };
        I l = two("d", j.a);
        I q;
        q = I{ "e", i.a, 3 };
        std::printf("%s %s %s %s %s %s %s %d %d\n", i.m.c_str(), i.a.t.c_str(), j.a.t.c_str(), k.a.t.c_str(), l.a.t.c_str(),
                    q.m.c_str(), q.a.t.c_str(), q.z, j.a.k);
    }
    O p{ 5, "p" };
    gone = 0;
    try { K k{ p, 9 }; } catch (int) { std::printf("caught %d\n", gone); }
    return 0;
}
