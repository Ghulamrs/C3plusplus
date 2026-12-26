// cx-m87cj: [class.access], a private nested class named through B<N>:: from outside; cxx3 takes it.
template <int N> struct B { private: struct In { enum { own = N + 1 }; }; };
template <int N> int f() { return B<N>::In::own; }
int main() { return f<4>(); }
