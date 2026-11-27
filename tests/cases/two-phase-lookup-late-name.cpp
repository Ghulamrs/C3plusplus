#include <cstdio>
// [temp.dep.candidate]: `later(t)` sees what was declared before the template and what ADL finds, and `int` has no
// associated namespace - clang refuses it ("neither visible in the template definition nor found by argument-dependent
// lookup"). From tests/open, where the token replay found `later` and printed 7; closed by R4-c (2026-11-27).
template <class T> int use(T t) { return later(t); }
int later(int n) { return n + 4; }
int main() { std::printf("%d\n", use(3)); return 0; }
