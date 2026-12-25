// A default argument is read in the scope of its declaration ([dcl.fct.default]/5), where T is no name.
template <class U> int size(U u, int n = sizeof(T)) { return n + u; }
int main() { return size(3); }
