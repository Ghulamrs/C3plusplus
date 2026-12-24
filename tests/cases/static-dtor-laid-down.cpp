// [basic.start.term]/1: an object of static storage whose class has a destructor and no constructor is laid down as
// data and destroyed at exit all the same, in the reverse order of its completion among the objects built.
#include "lifetime.h"
struct Watch { Watch() { atexit(lfReport); } } watch;     // registered first, so printed last
struct A { int k; ~A() { printf("~A %d\n", k); lfGone(this, "A"); } };
struct M { A a; int z; };
struct B : A { };
struct Ct { int k; Ct(int n); ~Ct(); };
Ct::Ct(int n) : k(n) { printf("Ct %d\n", k); lfBuilt(this, "Ct"); }
Ct::~Ct() { printf("~Ct %d\n", k); lfGone(this, "Ct"); }
int next(int n) { printf("next %d\n", n); return n; }

static A one = { 1 };
Ct two(2);
const A three = { 3 };
A four[2] = { { 41 }, { 42 } };
M five = { { 5 }, 0 };
B six;
A seven = { next(7) };
extern A eight;
A eight = { 8 };
namespace N { A nine = { 9 }; namespace { A ten = { 10 }; } }
A bare[2];
A sized[] = { { 51 }, { 52 }, { 53 } };
A grid[2][2] = { { { 61 }, { 62 } }, { { 63 }, { 64 } } };
struct H { static A s; static const A c; static A t[2]; static A d; };
A H::s = { 11 };
const A H::c = { 12 };
A H::t[2] = { { 13 }, { 14 } };
A H::d;

void mark(const A &a) { lfBuilt(&a, "A"); }

int local(int n, bool first) {
    static A l = { 20 };
    static A m;
    static const A c = { 21 };
    static A dyn = { next(n) };
    static A arr[2] = { { 23 }, { 24 } };
    static M mm = { { 25 }, 1 };
    static A plain[2];
    m.k = 26;
    plain[0].k = 27; plain[1].k = 28;
    if (first) {
        mark(l); mark(m); mark(c); mark(dyn); mark(arr[0]); mark(arr[1]); mark(mm.a); mark(plain[0]); mark(plain[1]);
    }
    return l.k + c.k + dyn.k + arr[1].k + mm.a.k;
}

int main() {
    six.k = 6;
    bare[0].k = 43; bare[1].k = 44;
    H::d.k = 15;
    mark(one); mark(three); mark(four[0]); mark(four[1]); mark(five.a); mark(six); mark(seven); mark(eight);
    mark(N::nine); mark(N::ten); mark(bare[0]); mark(bare[1]); mark(sized[0]); mark(sized[1]); mark(sized[2]);
    mark(grid[0][0]); mark(grid[0][1]); mark(grid[1][0]); mark(grid[1][1]);
    mark(H::s); mark(H::c); mark(H::t[0]); mark(H::t[1]); mark(H::d);
    printf("%d %d\n", one.k + two.k + three.k + four[1].k + five.a.k, eight.k + N::nine.k + N::ten.k + sized[2].k);
    printf("%d\n", H::s.k + H::c.k + H::t[1].k);
    const int a = local(22, true);
    const int b = local(99, false);
    printf("%d %d\n", a, b);
    return 0;
}
