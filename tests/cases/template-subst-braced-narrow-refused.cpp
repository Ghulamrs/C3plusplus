// cx-rvT: a braced scalar in a body made from the read may not narrow under its binding ([dcl.init.list]/3).
template <class T> int f(T a) { int k{a}; return k; }
int main() { return f(1) + f(2LL); }
