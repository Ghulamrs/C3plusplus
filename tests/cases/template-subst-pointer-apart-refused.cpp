// A pointer assigned one to another type's under the binding, which the read of the body leaves to it.
template <class T, class U> int f() { T *p = 0; U *q = 0; p = q; return p == 0; }
int main() { return f<const int, int>() + f<int, char>(); }
