// A static-storage double from an integer division is folded in floating: 3.5 where 7 / 2 is 3 (cx-m87e, 2026-12-23).
// `8u / 3`, not exact in a double, is refused by that fold as past a double's precision.
extern "C" int printf(const char *, ...);
double q = 7 / 2;
int main() { printf("%g\n", q); return 0; }
