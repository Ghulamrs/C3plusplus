// [dcl.type]/1: a cv-qualifier may follow the type name it qualifies - `L const *p`, `S const &s` - in a
// parameter, a local and an object at namespace scope; cppparse's windows.h writes `LONG volatile*`.
extern "C" int printf(const char *, ...);

typedef long L;
struct S { int v; };
static S const g = {9};

static long first(L const *p) { return p[0]; }
static int value(S const &s) { return s.v; }

int main() {
    L const a[2] = {7, 8};
    S const s = {5};
    L const *p = a;
    printf("%ld %d %ld %d\n", first(p), value(s), p[1], value(g));
    return 0;
}
