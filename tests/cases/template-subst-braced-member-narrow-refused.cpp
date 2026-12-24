// cx-mend10: a member's braced initialiser may not narrow under the binding ([dcl.init.list]/3).
template <class T> struct W { int k; W(T a) : k{a} {} };
int main() { W<int> a(1); W<double> b(6); return a.k + b.k; }
