// A failure outside the immediate context ([temp.deduct]/8): W<int>'s own member is ill-formed, a hard error.
template <class T> struct W { typedef typename T::type type; };
template <class T> typename W<T>::type f(T) { return 0; }
int f(...) { return 1; }
int main() { return f(1); }
