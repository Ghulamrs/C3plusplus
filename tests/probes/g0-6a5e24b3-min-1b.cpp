#include <cstdio>
int evals = 0;
struct L { int r; long w; static L all() { L l = {7, 11}; return l; } };
int comma(bool b) { L l = b ? (evals += 1, L::all()) : (evals += 10, L()); return l.r; }
int main() {
    int r = comma(true) + comma(false);
    printf("%d %d\n", r, evals);
    return 0;
}
