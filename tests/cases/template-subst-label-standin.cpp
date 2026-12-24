// [stmt.switch]/2: two labels of a switch whose values stand in alike in the read are held apart, or twice, under each binding.
extern "C" int printf(const char *, ...);
template <int N> int signs(int x) { switch (x) { case N: return 1; case -N: return 2; case N + 100: return 3; default: return 0; } }
template <class T> int sizes(unsigned x) { switch (x) { case sizeof(T): return 1; case sizeof(T) * 2: return 2; case 3: return 3; default: return 0; } }
template <class T> int named(unsigned x) { enum { E = sizeof(T) }; switch (x) { case E: return 1; case E * 3: return 2; default: return 0; } }
template <int N> struct S { template <int K> int both(int x) const { switch (x) { case N * K: return 1; case N - K: return 2; default: return 0; } } };
int main() {
    printf("%d %d %d %d\n", signs<3>(3), signs<3>(-3), signs<3>(103), signs<7>(3));
    printf("%d %d %d %d\n", sizes<char>(1), sizes<char>(2), sizes<int>(8), sizes<int>(3));
    printf("%d %d %d\n", named<char>(3), named<int>(4), named<int>(5));
    S<4> s;
    printf("%d %d %d\n", s.both<2>(8), s.both<2>(2), s.both<3>(5));
    return 0;
}
