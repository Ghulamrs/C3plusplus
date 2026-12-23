// A pointer to rows of N assigned an array of rows of N + 1.
template <int N> int f() { int a[2][N + 1]; int (*p)[N]; p = a; return p != 0; }
int main() { return f<2>(); }
