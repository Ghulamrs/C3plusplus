// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt06_nondependent_wrong_arity.cpp`
// [temp.res]/8: g takes one int, and g(1, 2) depends on nothing.
int g(int);
template <class T> int f(T) { return g(1, 2); }
int main() { return 0; }
