// Two member function templates `take(T)` and `take(T *)`, called with an `int *`: clang picks `take(T *)`
// ([temp.func.order]) - const, non-const and static members, either declaration order, a const object, and a
// reference parameter beside the pointer one. Found by lane m8r5s6, 2026-12-04 (cxx1 took the first that deduced).
#include <stdio.h>
struct P1 { template<class T> int take(T) const { return 1; } template<class T> int take(T *) const { return 2; } };
struct P2 { template<class T> int take(T) const { return 1; } template<class T> int take(T *) const { return 2; } };
struct P3 { template<class T> int take(T) { return 1; } template<class T> int take(T *) { return 2; } };
struct P4 { template<class T> static int take(T) { return 1; } template<class T> static int take(T *) { return 2; } };
struct P5 { template<class T> int take(T *) const { return 2; } template<class T> int take(T) const { return 1; } };
struct Q1 {
    int n;
    template<class T> int take(T) const { return n + 1; }
    template<class T> int take(const T *) const { return n + 2; }
};
struct Q2 {
    template<class T> int take(const T &) { return 1; }
    template<class T> int take(T *) { return 2; }
};
struct Q3 {
    template<class T> int take(T &) { return 1; }
    template<class T> int take(T *) { return 2; }
};
int main() {
    int k = 7;
    int *p = &k;
    const int c = 3;
    P1 a; P2 b; P3 d; P5 e;
    int r1 = a.take(&k);
    int r2 = b.take(k);
    int r3 = b.take(&k);
    int r4 = d.take(&k);
    int r5 = P4::take(&k);
    int r6 = e.take(&k);
    printf("%d %d %d %d %d %d\n", r1, r2, r3, r4, r5, r6);
    const Q1 q = { 10 };
    int s1 = q.take(&c);
    int s2 = q.take(c);
    Q2 u;
    int s3 = u.take(&k);
    int s4 = u.take(k);
    Q3 v;
    int s5 = v.take(p);
    int s6 = v.take(k);
    printf("%d %d %d %d %d %d\n", s1, s2, s3, s4, s5, s6);
    return 0;
}
