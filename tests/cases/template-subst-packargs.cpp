// A value pack's stand-in in a template argument list of a function's body, where no node of the read keeps it:
// a pattern (`Sum<(Ns * 2)...>`), the pack beside other arguments, one member a class inside a call's pattern. Each
// replays under -templates=subst; made from the read's stand-ins `twice<1, 2, 3>` was 6 for 12.
extern "C" int printf(const char *, ...);

int add() { return 0; }
int add(int a) { return a; }

template <int N> struct Ten { static const int value = N * 10; int get() const { return N; } };
template <int... Ns> struct Sum;
template <> struct Sum<> { static const int value = 0; };
template <int N, int... Rest> struct Sum<N, Rest...> { static const int value = N + Sum<Rest...>::value; };

template <int... Ns> int twice() { return Sum<(Ns * 2)...>::value; }
template <int... Ns> int plain() { return Sum<Ns...>::value; }
template <int... Ns> int spread() { return Sum<0, Ns..., 4>::value; }
template <int... Ns> int nested() { return static_cast<int>(Sum<((Ns) * (3))...>::value) + add(Ns...); }
template <int... Ns> int each() { return add(Ten<Ns>::value...); }
template <int... Ns> int objects() { return add(Ten<Ns>().get()...); }
template <int M, int... Ns> int beside() { return Ten<M>::value + (int)sizeof...(Ns); }

int main() {
    printf("%d %d %d\n", twice<1, 2, 3>(), twice<>(), plain<4, 5, 6>());
    printf("%d %d %d\n", spread<1, 2>(), nested<6>(), each<4>());
    printf("%d %d\n", objects<5>(), beside<2, 7, 8>());
    return 0;
}
