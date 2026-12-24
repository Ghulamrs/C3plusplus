// [class.dtor]/11 for a class template's static member, instantiated where it is used.
class Q { ~Q() {} public: int a; };
template <class T> struct C { static T m; };
template <class T> T C<T>::m;
int main() { return C<Q>::m.a; }
