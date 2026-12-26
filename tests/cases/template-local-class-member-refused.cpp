// [class.ctor]/5: a local class whose member the binding makes a class with no default constructor is not built.
struct R { R(int); int v; };
template <class T> int f(T x) { struct L { T m; int k; }; L l; l.k = 1; return l.k; }
int main() { R r(1); return f(r); }
