// [class.copy]/32: the same, private, over a class template.
template <class T> class M { M(const M &) {} public: T a; M() : a() {} ~M() {} }; template <class T> M<T> f() { M<T> r; return r; }
int main() { f<int>(); return 0; }
