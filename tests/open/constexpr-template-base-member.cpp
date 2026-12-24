// Open: a constexpr member of a base called on a constexpr object of a class with two bases.
extern "C" int printf(const char *, ...);
template <class T> struct Pad { int pad; constexpr Pad() : pad(9) {} constexpr int padded() const { return pad; } };
template <class T> struct Kept { T k; constexpr Kept(T a) : k(a) {} constexpr int kept() const { return k; } };
template <class T> struct Two : Pad<T>, Kept<T> { constexpr Two(T a) : Pad<T>(), Kept<T>(a) {} };
constexpr Two<short> t(5);
static_assert(t.kept() == 5 && t.padded() == 9, "Two");
int main() { char d[t.kept()]; printf("%d %d\n", (int)sizeof d, t.padded()); return 0; }
