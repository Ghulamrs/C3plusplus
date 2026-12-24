// Accepted in both modes: a copy of a private base made from the derived object outside the class ([class.access.base]/5). cx-rvT.
struct Bs { int b; Bs() : b(20) {} };
struct Y : Bs { }; struct X : private Bs { };
template <class U> int gen(const U &t) { Bs c = t; return c.b; }
int main() { Y y; X x; return gen(y) + gen(x); }
