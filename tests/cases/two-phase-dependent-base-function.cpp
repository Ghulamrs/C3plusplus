// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p144/p144neg/tln2_dependent_base_function.cpp`
// [temp.dep]/3: get is a member function of the dependent base alone.
template <class T> struct B { int get() { return 1; } };
template <class T> struct D : B<T> { int f() { return get(); } };
int main() { D<int> d; return d.f(); }
