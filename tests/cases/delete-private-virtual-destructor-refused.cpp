// [class.access]/5, [expr.delete]: a delete through a virtual destructor asks the static type's access.
template <class T> struct A { T v; virtual int g() const { return v; } private: virtual ~A() {} };
int main() { A<int> *a = new A<int>(); delete a; return 0; }
