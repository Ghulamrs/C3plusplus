// [dcl.init]/15: a class template's static data member of its own class, defined outside it from a parenthesised value: `A<T> A<T>::one(5);`
// is an object, no parameter list. Refused here ("expected a type"), in both modes; `= A<T>(5)` is taken.
extern "C" int printf(const char *, ...);
template <class T> struct A { T v; static A one; explicit A(T x) : v(x) {} };
template <class T> A<T> A<T>::one(5);
int main() {
    printf("%d\n", A<int>::one.v);
    return 0;
}
