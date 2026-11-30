// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt08_missing_typename.cpp`
// [temp.res]/3: T::type names a type only with typename in front of it.
template <class T> void f() { T::type *x = 0; (void)x; }
int main() { return 0; }
