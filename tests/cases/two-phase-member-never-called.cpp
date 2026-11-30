// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt07_member_of_used_class_never_called.cpp`
// [temp.res]/10: S<int> is made, m never is - its body names a function declared nowhere.
template <class T> struct S { int v; int m() { return undeclared(v); } };
int main() { S<int> s; s.v = 0; return s.v; }
