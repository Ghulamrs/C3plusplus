// [except.spec]/5: an override that may throw over a base's virtual declared noexcept.
template <class T> struct A { T v; A() : v(T(1)) {} virtual int f(T) noexcept { return 1; } };
template <class T> struct D : A<T> { int f(int) { return 2; } };
int main() { D<int> d; return d.f(1); }
