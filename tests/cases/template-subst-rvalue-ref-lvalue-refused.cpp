// cx-rvT: `T &&r = a` in a body made from the read binds no lvalue of its own type ([dcl.init.ref]/5).
template <class T> int f(T a) { T &&r = a; return r; }
int main() { return f<const int &>(1) + f(1); }
