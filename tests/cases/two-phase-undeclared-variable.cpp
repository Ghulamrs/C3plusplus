// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt03_undeclared_variable.cpp`
// [temp.res]/10: `missing` depends on nothing and is declared nowhere.
template <class T> int f(T) { return missing + 1; }
int main() { return 0; }
