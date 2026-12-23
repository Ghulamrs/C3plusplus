// [class.member.lookup]/7: an enumerator two bases declare, in a template's static data definition.
extern "C" int printf(const char *, ...);
struct A { enum { k = 1 }; }; struct B { enum { k = 2 }; }; template <class X> struct D : A, B { static int v; }; template <class X> int D<X>::v = k; int main() { return D<int>::v; }
