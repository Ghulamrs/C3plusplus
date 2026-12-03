// SFINAE trials a substitution decides with no re-read, -templates=subst (R5's sfinae-trials, step 1): a candidate that forms
// is declared from its substituted signature, one whose member type is missing drops; neither falls back. The check holds each.
extern "C" int printf(const char *, ...);

struct A { typedef int type; int v; };
struct B { int v; };

template <class T> typename T::type pick(T *p) { return p->v + 100; }
int pick(const void *) { return 2; }
template <class T> T twice(T x) { return x + x; }
template <class T> int sum(const T &a, const T &b) { return a.v + b.v; }

int main() {
    A a = { 5 };
    B b = { 7 };
    printf("%d %d %d %d\n", pick(&a), pick(&b), twice(21), sum(b, b));
    return 0;
}
