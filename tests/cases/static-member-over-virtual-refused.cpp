// [class.static.mfct]/2: a static member with a base's virtual's name and parameters, the types equal under the binding.
struct B { virtual int f(int) const { return 1; } };
template <class T> struct D : B { static int f(T) { return 2; } };
int main() { return D<int>::f(1); }
