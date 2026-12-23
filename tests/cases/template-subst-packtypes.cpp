// A value pack of any integer type expanded in a function's body: each member its own value, at the pack's declared type -
// by what is printed, by sizeof and by the overload its type picks.
extern "C" int printf(const char *, ...);

int pick(int) { return 1; }
int pick(char) { return 2; }
int pick(bool) { return 3; }
int pick(unsigned) { return 4; }
int pick(short) { return 5; }
int pick(long long) { return 6; }
int pick(unsigned long long) { return 7; }
enum Colour { Red, Green, Blue };
int pick(Colour) { return 8; }

int join() { return 0; }
int join(int a) { return a; }
int join(int a, int b) { return a * 10 + b; }
int join(int a, int b, int c) { return a * 100 + b * 10 + c; }

template <char... Cs> int chars() { const char s[] = { Cs..., 'z' }; return join(pick(Cs)...) * 1000 + (int)sizeof(s) * 100 + s[0] - 'a'; }
template <bool... Bs> int bools() { return join(pick(Bs)...) * 1000 + join((Bs ? 2 : 1)...); }
template <short... Ss> int shorts() { int a[] = { Ss..., 0 }; return join(pick(Ss)...) * 1000 + join((int)sizeof(Ss)...) + a[0]; }
template <unsigned... Us> int wraps() { return join((Us - 1u > Us)...) * 1000 + join(pick(Us)...); }
template <unsigned... Us> int promoted() { return join(pick(Us + 0)...); }
template <char... Cs> int summed() { return join(pick(Cs + 0)...) * 10 + (int)sizeof...(Cs); }
template <unsigned long long... Us> unsigned long long wide() { unsigned long long a[] = { Us..., 5ULL }; return a[0]; }
template <long long... Ls> long long low() { long long a[] = { Ls..., 5LL }; return a[0] - 1; }
template <Colour... Cs> int colours() { const Colour c[] = { Cs..., Red }; return join(pick(Cs)...) * 10 + (int)c[0]; }

template <class T, T... Vs> int typed() { T a[] = { Vs..., T() }; return join(pick(Vs)...) * 1000 + (int)sizeof(a[0]) * 100 + (int)a[0]; }
template <class T, T... Vs> int deduced() { auto t = join((int)sizeof(Vs)...); return t * 10 + (int)sizeof...(Vs); }

template <class T, T... Vs> struct Seq { static const int size = sizeof...(Vs); };
template <class T, T... Vs> int listed(Seq<T, Vs...>) { T a[] = { Vs..., T() }; return join(pick(Vs)...) * 100 + (int)a[0] + Seq<T, Vs...>::size; }

int main() {
    printf("%d %d %d\n", chars<'b', 'c'>(), chars<'d'>(), chars<>());
    printf("%d %d\n", bools<true, false, true>(), bools<false>());
    printf("%d %d\n", shorts<-3, 4>(), shorts<300>());
    printf("%d %d %d\n", wraps<0u, 1u>(), wraps<4000000000u>(), promoted<1u, 2u>());
    printf("%d %d\n", summed<'a', 'b'>(), summed<>());
    printf("%llu %llu\n", wide<18446744073709551615ULL, 1ULL>(), wide<>());
    printf("%lld %lld\n", low<-9000000000LL>(), low<7LL, 8LL>());
    printf("%d %d\n", colours<Blue, Green>(), colours<>());
    printf("%d %d %d\n", typed<int, 4, 5>(), typed<char, 'A'>(), typed<bool, true, false>());
    printf("%d %d %d\n", typed<unsigned long long, 6ULL>(), typed<short, 7, 8>(), typed<Colour, Green>());
    printf("%d %d %d\n", deduced<char, 'a', 'b'>(), deduced<long long, 1>(), deduced<int>());
    printf("%d %d %d\n", listed(Seq<int, 1, 2>()), listed(Seq<char, 'a'>()), listed(Seq<unsigned long long, 3, 4, 5>()));
    return 0;
}
