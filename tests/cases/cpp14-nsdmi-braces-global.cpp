// The same rule at file scope, laid out as constant bytes.
#include <cstdio>
struct S { int i = 1; int j = 2; int k = 3; };
S s = {5, 6};
S t[2] = { { 7 } };
int main() { std::printf("%d %d %d %d %d %d\n", s.i, s.j, s.k, t[0].j, t[1].i, t[1].k); return 0; }
