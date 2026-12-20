// [dcl.init.aggr]/3 with C++14's member initialisers: locals, nested lists, arrays, new, return, throw,
// a member's own braces, a static local and an argument - each member past the list takes its initialiser.
#include <cstdio>
#include <string>
#include <vector>
struct S { int a; int b = 7; long c = 3; };
struct N { std::string name = "none"; int n = 2; std::vector<int> v; };
struct Arr { S s[3]; int z; };
struct Fail { std::string message; bool unsupported = false; int pos = -1; };
struct Op { enum K { Reg, Imm } kind; const char *r; int k = 0; bool f = false; std::vector<int> list; int tail = 5; };
struct Holder { S s{ 1, 2 }; Holder() {} };
S make(int x) { return { x }; }
Op reg(const char *r) { return { Op::Reg, r, 0, false, {}, 0 }; }
int sum(S s) { return s.a + s.b + int(s.c); }
S g{};
S gs[2] = { { 1 } };
int main() {
    S e{};
    S f = {};
    N n{};
    N m{ "x" };
    Arr arr{ { { 1 }, { 2, 3 } } };
    std::vector<N> vs;
    vs.push_back(N{ "p", 4 });
    static S st{ 9 };
    S r = make(5);
    Op o = reg("rax");
    Holder h;
    int got = 0;
    try { throw Fail{ "bad" }; } catch (const Fail &x) { got = x.pos + (x.unsupported ? 10 : 0); std::printf("%s ", x.message.c_str()); }
    std::printf("%d %d %ld | %d %d %ld | %s %d | %s %d | %d %d %d %d %d %d %d\n", e.a, e.b, e.c, f.a, f.b, f.c,
                n.name.c_str(), n.n, m.name.c_str(), m.n, arr.s[0].b, arr.s[1].c, arr.s[2].b, arr.z, g.b, gs[0].b, gs[1].b);
    std::printf("%s %d | %d %d | %d %s %d %d | %d %d | %d %d\n", vs[0].name.c_str(), vs[0].n, st.a, st.b, r.a, o.r, o.k, o.tail,
                h.s.b, int(h.s.c), sum({ 1 }), got);
}
