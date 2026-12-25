// [stmt.ambig]/1: `T(k);` can be a declaration, so it is one, and k is declared twice.
struct T { int v; T(int a) : v(a) {} };
int main() { int k = 1; T(k); return 0; }
