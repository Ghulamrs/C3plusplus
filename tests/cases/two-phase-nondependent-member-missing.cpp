// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt13_nondependent_member_missing.cpp`
// [temp.res]/8: q is an int, and an int has no member called size - nothing here depends on T.
template <class T> int f(T) { int q = 0; return q.size(); }
int main() { return 0; }
