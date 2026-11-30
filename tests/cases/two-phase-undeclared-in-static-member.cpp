// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt10_undeclared_in_class_template_static.cpp`
// [temp.res]/10: a member function of a class template never used, naming nothing declared.
template <class T> struct S { static int get() { return Nowhere::value; } };
int main() { return 0; }
