#include <cstdio>
#include <vector>
#include <string>
int moves = 0, copies = 0, dtors = 0, ctors = 0;
struct Block { int begin = 0, end = -1; std::vector<int> marks; };
struct Track { int v; Track() : v(1) { ctors++; } Track(const Track &o) : v(o.v) { ctors++; } ~Track() { dtors++; }
               Track &operator=(const Track &o) { v = o.v + 10; copies++; return *this; } Track &operator=(Track &&o) { v = o.v + 100; o.v = -1; moves++; return *this; } };
struct CopyOnly { int v; CopyOnly() : v(2) {} CopyOnly &operator=(const CopyOnly &o) { v = o.v + 10; copies += 100; return *this; } };
struct Plain { int a; double b; char c[4]; };
struct Str { std::string s; int n = 3; };
struct WithArg { int v; WithArg(int x = 6) : v(x) {} };
template <class E> struct Flow {
    std::vector<Block> blocks;
    template <class Fn> void build(int n, Fn cut) {
        Block cur;
        for (int k = 0; k < n; ++k) { cur.marks.push_back(k); if (cut(k)) { cur.end = k; blocks.push_back(cur); cur = Block(); cur.begin = k + 1; } }
        blocks.push_back(cur);
    }
    template <class Fn> int others(Fn f) {
        Track t; t.v = 50; t = Track(); int r = t.v;
        CopyOnly c; c.v = 60; c = CopyOnly(); r += c.v * 1000;
        Plain p; p.a = 9; p.b = 2.5; p.c[3] = 'x'; p = Plain(); r += (p.a + (int)p.b + p.c[3]) * 7;
        Str s; s.s = "long enough to allocate on the heap, surely"; s.n = 8; s = Str(); r += (int)s.s.size() * 100000 + s.n * 1000000;
        WithArg w(1); r += w.v * 10000000;
        return r + f(0);
    }
    template <class Fn> int chain(Fn f) { Track a, b; a.v = 7; b.v = 8; a = b = Track(); Block x, y; x.end = 4; y.marks.push_back(1); x = y = Block(); return a.v + b.v + x.end + (int)y.marks.size() + f(1); }
    template <class Fn> int member(Fn f) { blocks.clear(); blocks.push_back(Block()); blocks[0].end = 5; blocks[0].marks.push_back(2); blocks[0] = Block(); held = Track(); return blocks[0].end + (int)blocks[0].marks.size() + held.v + f(2); }
    Track held;
};
static bool third(int k) { return k % 3 == 2; }
static int idf(int k) { return k; }
int main() {
    {
        Flow<int> g; g.build(8, third);
        printf("%d %d %d %d\n", static_cast<int>(g.blocks.size()), g.blocks[1].begin, g.blocks[1].end, static_cast<int>(g.blocks.back().marks.size()));
        int r1 = g.others(idf), r2 = g.chain(idf), r3 = g.member(idf);
        printf("%d %d %d %d %d\n", r1, r2, r3, moves, copies);
    }
    printf("%d\n", ctors - dtors);
    return 0;
}
