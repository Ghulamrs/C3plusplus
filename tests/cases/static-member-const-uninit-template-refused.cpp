// [dcl.init]/7 in a class template: the definition with no initialiser is instantiated where the member is used.
struct Q { int a; };
template <class T> struct C { static const T m; };
template <class T> const T C<T>::m;
int main() { return C<Q>::m.a; }
