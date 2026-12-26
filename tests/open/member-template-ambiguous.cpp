// cx-m87cj: [over.match.best], two member templates of one signature both formed: ambiguous; cxx3 takes the first.
template <bool B, class T = void> struct enable_if {}; template <class T> struct enable_if<true, T> { typedef T type; };
struct S { template <class U> typename enable_if<sizeof(U) == 4, int>::type f(U) { return 1; } template <class U> typename enable_if<sizeof(U) != 2, int>::type f(U) { return 2; } };
int main() { S s; return s.f(4); }
