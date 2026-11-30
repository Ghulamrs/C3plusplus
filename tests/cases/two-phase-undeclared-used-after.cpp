// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt14_undeclared_used_after_definition.cpp`
// [temp.res]/10: later is declared after the template, and the call does not depend on T.
template <class T> int f(T) { return later(); }
int later() { return 1; }
int main() { return f(0); }
