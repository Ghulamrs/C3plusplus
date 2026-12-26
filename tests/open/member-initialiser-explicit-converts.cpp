// [class.base.init]/9, [dcl.init]/14: `= T(3)` copy-initialises the member, and an explicit constructor converts nothing.
struct M { int v; explicit M(int i) : v(i) {} };
template <class T> struct A { M m = T(3); };
int main() { A<int> a; return a.m.v; }
