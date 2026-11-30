// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt01_syntax_error_in_body.cpp`
// [temp.res]/8: a template body that is not a well-formed sequence of tokens is ill-formed where it is written.
template <class T> int f(T) { int x = ; return x; }
int main() { return 0; }
