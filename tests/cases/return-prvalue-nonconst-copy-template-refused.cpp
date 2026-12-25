// [class.copy]/32: 'return Y<T>();' of a class template's class where only 'Y(Y &)' could copy, which binds no temporary.
template <class T> struct Y { T v; Y() : v() {} Y(Y &o) : v(o.v) {} };
template <class T> Y<T> f() { return Y<T>(); }
int main() { return f<int>().v; }
