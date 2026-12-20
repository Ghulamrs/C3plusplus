#include <cstdio>
#include <cstdlib>
#include <new>
int news = 0, dels = 0, alive = 0;
void *operator new(std::size_t n) { news++; void *p = malloc(n); if (!p) throw std::bad_alloc(); return p; }
void operator delete(void *p) noexcept { if (p) dels++; free(p); }
struct In { In() { alive++; } ~In() { alive--; } };
struct Bad { In in; int v; Bad() : v(1) { throw 7; } ~Bad() { printf("never\n"); } };
struct Bad2 { In in; Bad b; ~Bad2() {} };
struct Own {
    int v; Own() : v(5) {}
    ~Own() {}
    static void *operator new(std::size_t n) { news += 100; return malloc(n); }
    static void operator delete(void *p) { dels += 100; free(p); }
};
template <class T> T *fresh() { return new T(); }
template <class T> struct F { static T *make() { T *p = new T(); return p; } };
int main() {
    try { fresh<Bad>(); } catch (int x) { printf("caught %d alive %d\n", x, alive); }
    try { F<Bad2>::make(); } catch (int x) { printf("caught %d alive %d\n", x, alive); }
    Own *o = fresh<Own>();
    Own *o2 = F<Own>::make();
    printf("%d %d\n", o->v, o2->v);
    delete o; delete o2;
    printf("%d %d\n", news, dels);
    return 0;
}
