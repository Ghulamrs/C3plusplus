// A class passed as the format of a qualified variadic function: no conversion to its scalar parameter.
#include <cstdio>
struct N { int v; };
template <class T> void show(T v) { std::printf(v, 1); }
int main() { N n = { 1 }; show(n); return 0; }
