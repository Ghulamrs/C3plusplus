// [temp.local]/8: in a member's definition outside the class template, a member of a non-dependent base hides the parameter
// of its name; this compiler answers 4, the parameter (cx-m87g: the instantiated class does not say which bases were dependent).
extern "C" int printf(const char *, ...);
struct B { enum { M = 90 }; };
template <int N> struct S : B { static int n; };
template <int M> int S<M>::n = M;
int main() { printf("%d\n", S<4>::n); return 0; }
