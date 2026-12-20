#include <cstdio>
#include <utility>
int cp = 0, mv = 0, gone = 0, conv = 0;
struct Both { int v; Both(int x) : v(x) {} Both(const Both &o) : v(o.v + 10) { cp++; } Both(Both &&o) : v(o.v + 100) { o.v = -1; mv++; } ~Both() { gone++; } };
struct CopyOnly { int v; CopyOnly(int x) : v(x) {} CopyOnly(const CopyOnly &o) : v(o.v + 10) { cp++; } };
struct MoveOnly { int v; MoveOnly(int x) : v(x) {} MoveOnly(MoveOnly &&o) : v(o.v + 100) { o.v = -1; mv++; } };
struct Implicit { int v; long long pad; };
struct NonConst { int v; NonConst(int x) : v(x) {} NonConst(NonConst &o) : v(o.v + 20) { cp++; } NonConst(NonConst &&o) : v(o.v + 200) { mv++; } };
struct Greedy { int v; Greedy(int x) : v(x) {} template <class T> Greedy(T &&t) : v(t.v + 1000) { conv++; } Greedy(const Greedy &o) : v(o.v + 10) { cp++; } Greedy(Greedy &&o) : v(o.v + 100) { mv++; } };
struct ByValue { int v; ByValue(int x) : v(x) {} ByValue(const ByValue &o) : v(o.v + 10) { cp++; } ByValue(ByValue &&o) : v(o.v + 100) { mv++; } ByValue(Both b) : v(b.v) {} };
template <class T> T *moved(T t) { return new T(std::move(t)); }
template <class T> T *copied(const T &t) { return new T(t); }
template <class T> T *fwd(T &&t) { return new T(std::forward<T>(t)); }
template <class T> T *cmoved(const T t) { return new T(std::move(t)); }
template <class T> int take(T *p) { int v = p->v; delete p; return v; }
int main() {
    Both b(1); CopyOnly c(2); Implicit i = { 4, 0 }; NonConst n(5); Greedy g(6); ByValue bv(7);
    int r0 = take(moved(b)), r1 = take(copied(b)), r2 = take(fwd(Both(3))), r3 = take(cmoved(b));
    int r4 = take(moved(c)), r5 = take(cmoved(c)), r6 = take(fwd(MoveOnly(3))), r7 = take(moved(i)), r8 = take(moved(n));
    const Greedy cg(6); int r9 = take(moved(cg)), r10 = take(copied(g)), r11 = take(moved(bv));
    std::printf("%d %d %d %d %d %d %d %d %d %d %d %d\n", r0, r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11);
    std::printf("%d %d %d %d\n", cp, mv, gone, conv);
    return 0;
}
