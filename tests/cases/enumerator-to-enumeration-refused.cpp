// [dcl.enum]/10: an enumerator is no value of another enumeration, in a template's static data definition too.
extern "C" int printf(const char *, ...);
enum F { b = 1 }; template <class T> struct S { enum E { a = 1 }; static F v; }; template <class T> F S<T>::v = a; int main() { return S<int>::v; }
