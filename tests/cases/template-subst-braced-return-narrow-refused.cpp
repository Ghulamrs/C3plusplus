// cx-mend10: nor a braced return value ([stmt.return]/2, [dcl.init.list]/3).
template <class T> int f(T a) { return {a}; }
int main() { return f(1) + f(2LL); }
