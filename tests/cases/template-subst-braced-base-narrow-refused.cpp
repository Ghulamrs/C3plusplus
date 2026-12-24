// cx-mend10: nor may a base's constructor argument, braced, once the binding has chosen the constructor ([dcl.init.list]/3).
struct Q { int v; Q(int x) : v(x) {} };
template <class T> struct A : Q { A(T a) : Q{a} {} };
int main() { A<int> a(1); A<double> b(6); return a.v + b.v; }
