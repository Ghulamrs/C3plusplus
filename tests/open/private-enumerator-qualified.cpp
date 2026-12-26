// A class's private enumerator named with its class from outside it, [class.access]/1: clang refuses it, and cxx3 takes it, in a
// template's default argument and in a plain function's alike.
class P { enum { k = 3 }; };
template <class T> struct A { int f(int n = P::k) { return n; } };
int main() { A<int> a; return a.f(); }
