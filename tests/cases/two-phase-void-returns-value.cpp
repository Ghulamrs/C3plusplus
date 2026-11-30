// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt09_void_returns_value.cpp`
// [stmt.return]/2: a void function returns no value, and the 1 depends on nothing.
template <class T> void f(T) { return 1; }
int main() { return 0; }
