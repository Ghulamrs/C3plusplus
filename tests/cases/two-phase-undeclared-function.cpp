// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt02_undeclared_function_no_dependent_argument.cpp`
// [temp.res]/10: g(1) depends on nothing, so g must be declared where the template is written.
template <class T> int f(T) { return nothere(1); }
int main() { return 0; }
