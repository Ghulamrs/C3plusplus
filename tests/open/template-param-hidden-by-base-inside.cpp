// [temp.local]/8: a member of a non-dependent base hides the class's own parameter of its name, inside the class and in a definition
// outside it under the class's names; this compiler answers 4, the parameter (cx-m87h: only a definition's other names are asked).
extern "C" int printf(const char *, ...);
struct B { enum { M = 90 }; };
template <int M> struct S : B { static int n; int f() { return M; } int g(); };
template <int M> int S<M>::n = M;
template <int M> int S<M>::g() { return M; }
int main() { S<4> s; printf("%d %d %d\n", S<4>::n, s.f(), s.g()); return 0; }
