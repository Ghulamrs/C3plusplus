// [temp.res]: a name the binding's nested class lacks.
template <int N> struct B { struct In { enum { own = N + 1 }; }; };
template <int N> int f() { return B<N>::In::none; }
int main() { return f<4>(); }
