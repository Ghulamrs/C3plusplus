// A value pack in a template argument list of a function's body: alone, beside other arguments, as a pattern, one member a
// class's argument, beside a second parameter's value. No list may hold a member's place for its value.
extern "C" int printf(const char *, ...);

int join() { return 0; }
int join(int a) { return a; }
int join(int a, int b) { return a * 10 + b; }
int join(int a, int b, int c) { return a * 100 + b * 10 + c; }

template <int... Ns> struct Sum;
template <> struct Sum<> { static const int value = 0; };
template <int N, int... Rest> struct Sum<N, Rest...> { static const int value = N + Sum<Rest...>::value; };
template <int N> struct Ten { static const int value = N * 10; char room[N + 1]; int get() const { return N; } };
template <char C> struct Letter { static const char value = C; };
template <bool... Bs> struct Bits { static const int count = sizeof...(Bs); };
template <class T, T V> struct Const { static const T value = V; };
template <int... Ns> int which(Sum<Ns...> *) { return sizeof...(Ns); }
int which(Sum<2, 4> *) { return 24; }
int which(Sum<1, 0> *) { return 10; }

template <int... Ns> int plain() { return Sum<Ns...>::value; }
template <int... Ns> int doubled() { return Sum<(Ns * 2)...>::value; }
template <int... Ns> int squared() { return Sum<(Ns * Ns + 1)..., 100>::value; }
template <int... Ns> int between() { return Sum<1000, Ns..., 2000>::value; }
template <int... Ns> int chosen() { return which((Sum<(Ns * 2)...> *)0) * 100 + which((Sum<Ns...> *)0); }
template <int... Ns> int apart() { return Sum<(Ns * 2)...>::value * 1000 + Sum<(Ns * 3)...>::value * 10 + (int)sizeof(Ten<Sum<(Ns + 1)...>::value>); }
template <int... Ns> int heads() { return Sum<1, Ns...>::value * 1000 + Sum<5, Ns...>::value * 10 + Sum<Ns..., 0>::value; }
template <int M, int... Ns> int mixed() { return Sum<M, (Ns + M)...>::value * 1000 + Sum<M + 1, Ns..., M>::value; }
template <int... Ns> int greater() { return Bits<(Ns > 2)...>::count * 10 + Sum<(Ns > 2)..., 7>::value; }
template <int... Ns> int each() { return join(Ten<Ns>::value...); }
template <int... Ns> int objects() { return join(Ten<Ns>().get()...); }
template <int... Ns> int sizes() { return join((int)sizeof(Ten<Ns + 1>)...); }
template <int M, int... Ns> int beside() { return Ten<M>::value + (int)sizeof...(Ns); }
template <int M, int... Ns> int both() { return Ten<M>::value * 100 + join(Ten<Ns + M>::value...); }
template <char... Cs> int letters() { return join((Letter<Cs>::value - 'a')...); }
template <class T, T... Vs> int consts() { return join((int)Const<T, Vs>::value...) * 10 + (int)sizeof(Const<T, T(1)>::value); }

int main() {
    printf("%d %d %d\n", plain<4, 5, 6>(), plain<7>(), plain<>());
    printf("%d %d %d\n", doubled<1, 2, 3>(), doubled<30>(), doubled<>());
    printf("%d %d\n", squared<2, 3>(), squared<>());
    printf("%d %d\n", between<1, 2>(), between<>());
    printf("%d %d\n", chosen<1, 2>(), chosen<1, 0>());
    printf("%d %d\n", apart<1, 2>(), apart<>());
    printf("%d %d\n", heads<1, 2>(), heads<>());
    printf("%d %d\n", mixed<2, 5, 6>(), mixed<3>());
    printf("%d %d\n", greater<1, 3, 5>(), greater<9>());
    printf("%d %d %d\n", each<4>(), each<1, 2>(), each<>());
    printf("%d %d\n", objects<5>(), objects<>());
    printf("%d %d\n", sizes<1, 4>(), sizes<0>());
    printf("%d %d\n", beside<2, 7, 8>(), beside<3>());
    printf("%d %d\n", both<1, 2, 3>(), both<4>());
    printf("%d %d\n", letters<'b', 'c'>(), letters<>());
    printf("%d %d\n", consts<int, 3, 4>(), consts<char, 5>());
    return 0;
}
