// A default argument is read in the scope of its declaration ([dcl.fct.default]/5): the caller's own T is not a name in size's.
template <class U> int size(U u, int n = sizeof(T)) { return n; }
template <class T> int run(T v) { return size(v); }
int main() { return run(3) - 4; }
