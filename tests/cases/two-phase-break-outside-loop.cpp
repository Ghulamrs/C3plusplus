// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt11_break_outside_loop.cpp`
// [stmt.break]/1: break outside a loop or switch, in a template never instantiated.
template <class T> void f(T) { break; }
int main() { return 0; }
