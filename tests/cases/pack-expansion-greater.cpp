// A `>` or `>>` inside parentheses is an operator ([temp.names]/3) in an expansion's pattern too; one that closes a
// cast's or a template-id's list is an angle still, and a `>>` may close two.
extern "C" int printf(const char *, ...);

int add(int a) { return a * 100; }
int add(int a, int b) { return a + b; }

template <class T> struct Box { T v; };
template <class T> struct Four { static const int value = 4; };
template <class T> struct Held { T v; Held(T x) : v(x) {} };
template <int N> struct Ten { static const int value = N * 10; };
template <int... Ns> struct Sum;
template <> struct Sum<> { static const int value = 0; };
template <int N, int... Rest> struct Sum<N, Rest...> { static const int value = N + Sum<Rest...>::value; };

template <int... Ns> int greater() { return add((Ns > 2)...); }
template <int... Ns> int listed() { int a[] = { (Ns > 2)... }; return a[0] * 10 + a[1]; }
template <int... Ns> int shifted() { return add((Ns >> 1)..., 1); }
template <int... Ns> int both() { return add((Ns < 2 || Ns > 4)..., 1); }
template <int... Ns> int inList() { return Sum<(Ns > 2)..., 7>::value; }
template <int... Ns> int angles() { return add(static_cast<int>(Ten<(Ns > 2)>::value)...); }
template <int... Ns> int twoClosed() { return add(Four<Box<int>>::value * Ns..., 1); }
template <int... Ns> int castClosed() { return add(static_cast<Held<Held<int>>>(Held<int>(Ns)).v.v..., 1); }

int main() {
    printf("%d %d %d\n", greater<5, 0>(), greater<5>(), listed<1, 9>());
    printf("%d %d %d\n", shifted<8>(), both<5>(), both<3>());
    printf("%d %d %d\n", inList<1, 3, 5>(), angles<1, 3>(), twoClosed<6>());
    printf("%d\n", castClosed<6>());
    return 0;
}
