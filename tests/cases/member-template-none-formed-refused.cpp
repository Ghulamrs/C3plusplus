// [temp.deduct]/8: neither member template's signature is formed, so the call has none.
template <bool B, class T = void> struct enable_if {}; template <class T> struct enable_if<true, T> { typedef T type; };
template <class T> struct S { template <class U> typename enable_if<sizeof(U) == 1, int>::type f(U) { return 1; } template <class U> typename enable_if<sizeof(U) == 2, int>::type f(U) { return 2; } };
int main() { S<int> s; return s.f(4); }
