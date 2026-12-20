#include <cstdio>
#include <climits>
#include <typeinfo>
struct V { long long v; V() : v(1) {} virtual ~V() {} virtual long long get() const { return v; } };
struct A : virtual V { long long a; A() : a(2) {} };
struct B : virtual V { long long b; B() : b(3) {} long long get() const { return v + b; } };
struct C : A, B { long long c; C() : c(4) {} };
struct E : C { long long e; E() : e(5) {} };
static inline long long neg(long long x) { return x == LLONG_MIN ? x : -x; }
static inline int shrink(int x, int d) { for (int i = 0; i < d; i++) { for (int j = 0; j < d; j++) x -= (x >> 3) + j; } return x; }
long long imm(long long x) { return (x + LLONG_MIN) ^ (x - LLONG_MAX) ^ (x & -9223372036854775807LL - 1) ^ (x * -2147483648LL); }
int idx(const int *p, long i, long j) { int s = 0; for (long k = 0; k < 3; k++) s += p[i + k * j] + p[k * 4 + j]; return s; }
int main() {
    E e; C c;
    V *pv = &e; A *pa = &c; B *pb = &e;
    printf("%lld %lld %d %d %d\n", pv->get(), pb->get(), dynamic_cast<C *>(pv) != 0, dynamic_cast<B *>(pa) == static_cast<B *>(&c), dynamic_cast<E *>(pa) == 0);
    printf("%lld %lld %lld %lld\n", neg(LLONG_MIN), neg(LLONG_MAX), imm(5), imm(-1));
    int arr[16]; for (int i = 0; i < 16; i++) arr[i] = i * i - 40;
    printf("%d %d %d %d\n", shrink(1000, 3), shrink(-1000, 4), idx(arr, 1, 2), idx(arr + 4, -1, 3));
    return 0;
}
