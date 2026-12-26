// [dcl.init.list]/7: `C<T>{a}` narrows under the binding.
template <class T> struct C { T t; C(T a) : t(a) {} };
template <class T> int f(double a) { return static_cast<int>(C<T>{a}.t); }
int main() { return f<int>(2.5); }
