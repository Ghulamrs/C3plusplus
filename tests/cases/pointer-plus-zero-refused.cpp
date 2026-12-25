// `0 + p` is arithmetic, and `0 - p` is not: [expr.add]/2 subtracts an integer from a pointer, never a pointer from an integer.
int main() { int a[2]; int *p = a; return (0 - p) != 0; }
