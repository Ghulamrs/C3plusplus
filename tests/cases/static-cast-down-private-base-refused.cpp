// [expr.static.cast]/11: down from a base not accessible where the cast stands.
struct P { int a; }; struct L { int n; };
template <class T> struct K : P, private L { T v; };
template <class T> struct W { static K<T> *down(L *x) { return static_cast<K<T> *>(x); } };
int main() { return W<int>::down(0) != 0; }
