// [class.copy]/23: a const member deletes the implicit copy assignment.
template <class T> struct C { const T n; int m; C(T a) : n(a), m(0) {} };
template <class T> void set(C<T> &a, const C<T> &b) { a = b; }
int main() { C<int> a(1), b(2); set(a, b); return a.n; }
