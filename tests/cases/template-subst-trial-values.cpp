// A trial whose signature computes a value, -templates=subst, folded from the read in its operands' own types: the bitwise
// operators and shifts, `~` and a difference that wraps unsigned, casts, the size of an array and of an expression. Each
// is asked where the condition holds and where it does not, by the type or by the value.
extern "C" int printf(const char *, ...);
typedef decltype(sizeof 0) size_type;

template <bool B, class T = void> struct enable_if {};
template <class T> struct enable_if<true, T> { typedef T type; };
struct Three { char c[3]; };

template <class T> typename enable_if<(sizeof(T) & 4) != 0, int>::type both(T) { return 1; }
template <class T> typename enable_if<(sizeof(T) & 4) == 0, int>::type both(T) { return 2; }
template <class T> typename enable_if<(sizeof(T) | 1) == 5, int>::type either(T) { return 3; }
template <class T> typename enable_if<(sizeof(T) | 1) != 5, int>::type either(T) { return 4; }
template <class T> typename enable_if<(sizeof(T) ^ 8) == 0, int>::type apart(T) { return 5; }
template <class T> typename enable_if<(sizeof(T) ^ 8) != 0, int>::type apart(T) { return 6; }
template <class T> typename enable_if<(sizeof(T) << 2) == 16, int>::type left(T) { return 7; }
template <class T> typename enable_if<(sizeof(T) << 2) != 16, int>::type left(T) { return 8; }
template <class T> typename enable_if<(sizeof(T) >> 2) == 2, int>::type right(T) { return 9; }
template <class T> typename enable_if<(sizeof(T) >> 2) != 2, int>::type right(T) { return 10; }
template <class T> typename enable_if<(~sizeof(T) > 100), int>::type inverted(T) { return 11; }
template <class T> typename enable_if<(sizeof(T) - 5 > 100), int>::type wrapped(T) { return 12; }
template <class T> typename enable_if<!(sizeof(T) - 5 > 100), int>::type wrapped(T) { return 13; }
template <class T> typename enable_if<((int)sizeof(T) - 5 < 0), int>::type below(T) { return 14; }
template <class T> typename enable_if<!((int)sizeof(T) - 5 < 0), int>::type below(T) { return 15; }
template <class T> typename enable_if<sizeof(T[3]) == 12, int>::type row(T) { return 16; }
template <class T> typename enable_if<sizeof(T[3]) != 12, int>::type row(T) { return 17; }
template <class T> typename enable_if<sizeof(T(1) + 1) == 4, int>::type grown(T) { return 18; }
template <class T> typename enable_if<sizeof(T(1) + 1) != 4, int>::type grown(T) { return 19; }
template <class T> typename enable_if<sizeof(T) == (int)4.9, int>::type cut(T) { return 20; }
template <class T> typename enable_if<sizeof(T) != (int)4.9, int>::type cut(T) { return 21; }
template <class T> typename enable_if<(unsigned char)(sizeof(T) + 252) == 0, int>::type narrow(T) { return 22; }
template <class T> typename enable_if<(unsigned char)(sizeof(T) + 252) != 0, int>::type narrow(T) { return 23; }

template <int N> struct Num { char c; };
template <size_type N> struct Big { char c; };
template <int N, int M> typename enable_if<(N - M > 0), int>::type more(Num<N>, Num<M>) { return 24; }
template <int N, int M> typename enable_if<!(N - M > 0), int>::type more(Num<N>, Num<M>) { return 25; }
template <size_type N, size_type M> typename enable_if<(N - M > 0), int>::type more(Big<N>, Big<M>) { return 26; }
template <size_type N, size_type M> typename enable_if<!(N - M > 0), int>::type more(Big<N>, Big<M>) { return 27; }

// A division by zero is no constant: the candidate drops, and what is left answers.
template <int N> typename enable_if<(8 / N > 1), int>::type over(Num<N>, int) { return 28; }
template <int N> int over(Num<N>, long) { return 29; }

int main() {
    char c = 'a'; int i = 1; double d = 2; Three t = { { 1, 2, 3 } };
    printf("%d %d %d\n", both(i), both(d), both(t));
    printf("%d %d %d\n", either(i), either(d), either(c));
    printf("%d %d\n", apart(d), apart(i));
    printf("%d %d %d %d\n", left(i), left(c), right(d), right(i));
    printf("%d %d %d %d %d\n", inverted(i), wrapped(i), wrapped(d), below(i), below(d));
    printf("%d %d %d\n", row(i), row(d), row(t));
    printf("%d %d %d %d\n", grown(c), grown(i), grown(d), cut(i));
    printf("%d %d %d\n", cut(d), narrow(i), narrow(d));
    printf("%d %d %d\n", more(Num<5>(), Num<2>()), more(Num<2>(), Num<5>()), more(Num<3>(), Num<3>()));
    printf("%d %d %d\n", more(Big<5>(), Big<2>()), more(Big<2>(), Big<5>()), more(Big<3>(), Big<3>()));
    printf("%d %d %d\n", over(Num<2>(), 0), over(Num<8>(), 0), over(Num<0>(), 0));
    return 0;
}
