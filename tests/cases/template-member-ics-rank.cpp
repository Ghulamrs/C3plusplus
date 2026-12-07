// Member function templates `take(T &)` beside `take(const T &)`: a non-const lvalue takes `T &` ([over.ics.rank]/3.2.6,
// the less const referent), a const one `const T &` ([temp.func.order]) - either declaration order, a class template's
// const members, a static member's second parameter. Lane m8r5s11, 2026-12-04 (cxx1 took the first that deduced, or the
// more specialized pattern before the conversions).
#include <stdio.h>
struct R1 { template<class T> int take(T &) { return 1; } template<class T> int take(const T &) { return 2; } };
struct R2 { template<class T> int take(const T &) { return 2; } template<class T> int take(T &) { return 1; } };
template<class U> struct R3 { template<class T> int take(T &) const { return 1; } template<class T> int take(const T &) const { return 2; } };
struct R4 { template<class T> static int put(int, T &) { return 1; } template<class T> static int put(int, const T &) { return 2; } };
int main() {
    int k = 7;
    const int c = 3;
    double d = 1.5;
    R1 a;
    R2 b;
    R3<char> e;
    int r1 = a.take(k);
    int r2 = a.take(c);
    int r3 = b.take(k);
    int r4 = b.take(c);
    printf("%d %d %d %d\n", r1, r2, r3, r4);
    int s1 = e.take(d);
    int s2 = e.take(c);
    int s3 = R4::put(0, k);
    int s4 = R4::put(0, c);
    printf("%d %d %d %d\n", s1, s2, s3, s4);
    return 0;
}
