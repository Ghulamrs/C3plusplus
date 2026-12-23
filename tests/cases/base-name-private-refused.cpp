// [class.access]/1: a base's private enumerator in a template's static data definition.
extern "C" int printf(const char *, ...);
class B { enum { k = 3 }; }; template <class X> struct D : B { static int v; }; template <class X> int D<X>::v = k; int main() { return D<int>::v; }
