// [temp.local]/7: in a member's definition outside the class, the class's M hides the parameter M (cx-m87e, 2026-12-23).
extern "C" int printf(const char *, ...);
template <int N> struct Hides { enum { M = 50 }; static int n; };
template <int M> int Hides<M>::n = M + 1;
int main() { printf("%d\n", Hides<7>::n); return 0; }
