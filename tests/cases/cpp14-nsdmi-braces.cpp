// [dcl.init.aggr]/1: from C++14 a class that writes an initialiser on a member
// is still an aggregate, so a braced list sets the members it names and the
// rest take their own initialisers.
#include <cstdio>
struct S { int i = 1; int j = 2; int k = 3; };
int main() { S s = {5, 6}; std::printf("%d %d %d\n", s.i, s.j, s.k); return 0; }
