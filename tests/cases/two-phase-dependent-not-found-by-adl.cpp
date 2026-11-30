// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p144/p144neg/tln4_dependent_not_found_by_adl.cpp`
// [temp.dep.candidate]: a dependent call sees what was declared before the template and what ADL finds - for int, nothing.
template <class T> int f(T t) { return after(t); }
int after(int v) { return v; }
int main() { return f(1); }
