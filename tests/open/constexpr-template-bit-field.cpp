// A bit-field read by a constexpr member: left to the replay; the answer is clang's in both modes.
extern "C" int printf(const char *, ...);
template <class T> struct B { int a : 3; T k; constexpr B(T x) : a(2), k(x) {} constexpr int low() const { return a; } constexpr int kept() const { return k; } };
constexpr B<int> b(7);
static_assert(b.low() == 2 && b.kept() == 7, "B");
int main() { char x[b.low()]; char y[b.kept()]; printf("%d %d\n", (int)sizeof x, (int)sizeof y); return 0; }
