// [dcl.enum]/10: a scoped enumerator is no argument of an int template parameter.
extern "C" int printf(const char *, ...);
template <int V> struct A { static const int v = V; }; template <int N> struct B { enum class E { k = N }; int f() const { return A<E::k>::v; } }; int main() { B<2> b; return b.f(); }
