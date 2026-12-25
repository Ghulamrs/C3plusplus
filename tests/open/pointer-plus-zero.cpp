// `p + 0`: pointer arithmetic whose integer is the literal 0 is refused as "'+' of a pointer" in every use; `p + 1` is taken.
extern "C" int printf(const char *, ...);
struct Point { int x, y; };
static int sum(const Point *p, int n) { int s = 0; for (int i = 0; i < n; i++) s += p[i].x; return s; }
int main() {
    Point ps[2] = { { 1, 2 }, { 3, 4 } };
    const Point *q = ps;
    printf("%d %d\n", sum(ps + 0, 2), sum(q + 0, 1));
    return 0;
}
