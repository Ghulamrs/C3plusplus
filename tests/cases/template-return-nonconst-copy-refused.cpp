// [class.copy]/32: `return Y<T>();` where Y copies from a non-const lvalue alone is ill-formed though elided, made or replayed.
template <class T> struct Y { T v; Y() : v() {} Y(Y &o) : v(o.v) {} }; template <class T> Y<T> f() { return Y<T>(); }
int main() { return f<int>().v; }
