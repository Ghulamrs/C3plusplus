// [dcl.constexpr]/6, /9: an instantiated constructor that leaves a member out is no constant constructor, so no object is constexpr by it.
template <class T> struct P { T a, b; constexpr P(T x) : a(x) {} };
constexpr P<int> p(3);
int main() { return p.a - 3; }
