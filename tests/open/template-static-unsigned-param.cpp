// `3 - U` with U an unsigned parameter is unsigned; a static data member's initialiser folds it as int (cx-m87e, 2026-12-23).
extern "C" int printf(const char *, ...);
template <unsigned U> struct W { static double under; };
template <unsigned U> double W<U>::under = 3 - U;
int main() { printf("%.0f\n", W<5>::under); return 0; }
