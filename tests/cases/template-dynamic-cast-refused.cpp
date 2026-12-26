// [expr.dynamic.cast]/6: the operand's class must be polymorphic, asked under the binding.
struct A { int a; }; struct B : A { int b; };
template <class T> T *f(A *p) { return dynamic_cast<T *>(p); }
int main() { A a; return f<B>(&a) != 0; }
