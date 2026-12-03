// Two member function templates `take(T)` and `take(T *)`, called with an `int *`: clang picks `take(T *)`
// ([temp.func.order]); cxx1 silently takes the one declared first (P5, declared the other way round, answers 2), plain and
// under -templates=subst, at 393a4fba and 4d01d02e alike - const, non-const and static. Found by lane m8r5s6, 2026-12-04.
#include <stdio.h>
struct P1 { template<class T> int take(T) const { return 1; } template<class T> int take(T *) const { return 2; } };
struct P2 { template<class T> int take(T) const { return 1; } template<class T> int take(T *) const { return 2; } };
struct P3 { template<class T> int take(T) { return 1; } template<class T> int take(T *) { return 2; } };
struct P4 { template<class T> static int take(T) { return 1; } template<class T> static int take(T *) { return 2; } };
struct P5 { template<class T> int take(T *) const { return 2; } template<class T> int take(T) const { return 1; } };
int main() {
    int k = 7;
    P1 a; P2 b; P3 c; P5 e;
    int r1 = a.take(&k);
    int r2 = b.take(k);
    int r3 = b.take(&k);
    int r4 = c.take(&k);
    int r5 = P4::take(&k);
    int r6 = e.take(&k);
    printf("%d %d %d %d %d %d\n", r1, r2, r3, r4, r5, r6);
    return 0;
}
