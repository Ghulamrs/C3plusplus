// cx-m87cj: [expr.dynamic.cast]/2, a dynamic_cast may not cast const away; cxx3 takes it, in a template and out of one.
struct A { virtual ~A() {} }; struct B : A { int b; };
template <class T> T *f(const A *p) { return dynamic_cast<T *>(p); }
int main() { B a; return f<B>(&a) != 0; }
