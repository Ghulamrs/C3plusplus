// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt04_undeclared_type.cpp`
// [temp.res]/10: Undeclared names no type, and depends on nothing.
template <class T> void f(T) { Undeclared u; (void)u; }
int main() { return 0; }
