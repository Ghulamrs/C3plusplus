// [temp.class.spec.mfunc]/1: a member defined for `Two<A *, B>` with no such partial specialization belongs to no class.
template <class A, class B> struct Two { A a; B b; int f(); };
template <class A, class B> struct Two<A, B *> { int f(); };
template <class A, class B> int Two<A, B *>::f() { return 1; }
template <class A, class B> int Two<A *, B>::f() { return 2; }
int main() { return 0; }
