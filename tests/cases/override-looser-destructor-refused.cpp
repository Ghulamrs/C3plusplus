// [except.spec]/5: a destructor written noexcept(false) over one written noexcept.
template <class T> struct A { T v; virtual ~A() noexcept {} };
template <class T> struct D : A<T> { ~D() noexcept(false) {} };
int main() { D<int> d; return 0; }
