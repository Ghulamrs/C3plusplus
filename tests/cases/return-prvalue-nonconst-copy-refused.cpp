// [class.copy]/32: 'return Y();' where only 'Y(Y &)' could copy, which binds no temporary.
struct Y { int v; Y() : v() {} Y(Y &o) : v(o.v) {} };
Y f() { return Y(); }
int main() { return f().v; }
