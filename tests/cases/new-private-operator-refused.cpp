#include <cstdlib>
class A { void *operator new(size_t n) { return malloc(n); } public: int v; };
int main() { A *p = new A; return p == 0; }
