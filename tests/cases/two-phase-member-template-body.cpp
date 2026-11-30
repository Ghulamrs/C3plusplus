// from cpp11 1.83 (C++Optimize c482b4ed) `tests/conformance/neg/p150/p150neg/dt12_member_template_body.cpp`
// [temp.res]/10: a member template of an ordinary class, never used, calling a function declared nowhere.
struct C { template <class T> int m(T) { return absent(2); } };
int main() { C c; (void)c; return 0; }
