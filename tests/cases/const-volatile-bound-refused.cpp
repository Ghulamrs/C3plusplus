// [expr.const]/2: a const volatile object's value is no constant expression, so no array's bound.
template <int N> int f() { const volatile int d = N; char a[d]; return sizeof(a); }
int main() { return f<3>(); }
