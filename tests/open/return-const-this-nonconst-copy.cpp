// Accepted in both modes: `return *this;` in a const member of a class whose implicit copy constructor takes a non-const
// reference, its member's being N(N &) ([class.copy]/8). cx-rvT.
struct N { N() {} N(N &) {} };
template <class T> struct Box { T v; Box() : v() {} Box self() const { return *this; } };
int main() { Box<int> a; a.self(); Box<N> b; b.self(); return 0; }
