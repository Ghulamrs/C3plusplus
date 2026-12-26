// [except.throw]/3: the exception object would be of an abstract class - taken, in a template.
struct A { virtual int g() const = 0; };
struct B : A { int g() const { return 1; } };
template <class T> void f(const T &r) { throw r; }
int main() { B b; const A &a = b; try { f(a); } catch (...) { } return 0; }
