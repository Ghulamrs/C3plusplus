// Accepted in both modes: a temporary of a class whose destructor is private ([class.dtor]/11). cx-rvT.
struct A { A() {} private: ~A() {} }; struct O { };
template <class T> void g() { T(); }
int main() { g<O>(); g<A>(); return 0; }
