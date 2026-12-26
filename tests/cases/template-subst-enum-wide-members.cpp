// A class template whose enumeration one binding holds in int and another does not: a nested class with a member of it, an array, a
// pointer, a switch, a member defined outside, a member template, a derived class and a function taking `typename Outer<N>::Mode`.
extern "C" int printf(const char *, ...);
const char *k(int) { return "int"; } const char *k(unsigned) { return "unsigned"; } const char *k(long long) { return "ll"; } const char *k(long) { return "ll"; } const char *k(unsigned long) { return "ull"; } const char *k(unsigned long long) { return "ull"; }
template <class T> const char *t(T) { return sizeof(T) == 8 ? "8" : "4"; }
template <long long N> struct Outer {
    enum Mode { Off, On = N };
    struct Inner { Mode m; int pad; bool on() const { return m == On && m > 0; } };
    Inner in; Mode list[2]; Mode *p;
    Outer() : p(list) { in.m = On; list[0] = Off; list[1] = On; }
    int which(Mode m) const { switch (m) { case Off: return 0; case On: return 1; } return -1; }
    const char *kind() const;
    template <class U> const char *both(U u) const { return u ? k(On) : t(Off); }
    static Mode most() { return On; }
    bool walk() const { return *(p + 1) == On && p[0] == Off; }
};
template <long long N> const char *Outer<N>::kind() const { return k(in.m); }
template <long long N> int take(typename Outer<N>::Mode m) { return sizeof(m) + (m > 0); }
template <long long N> struct Der : Outer<N> { long long v() const { return Outer<N>::On + 1; } int s() const { return sizeof(Outer<N>::Off); } };
template <class T> struct Lim { enum { digits = sizeof(T) * 8, mask = digits == 32 ? 0xFFFFFFFFu : 0xFFu }; static bool in(unsigned v) { return (v & mask) == v; } static unsigned long long m() { return mask; } static const char *k1() { return k(mask); } };
template <int N> int fact() { enum { r = N * 100000000, neg = -N }; return r / 7 + neg; }
template <unsigned N> int hi() { enum { r = N, two = 2 }; return (r > 0) + sizeof(two) + (two - 3 < 0); }
template <bool B> struct If { enum { yes = B, no = !B }; };
template <class T> struct Traits { enum { isInt = 0 }; }; template <> struct Traits<int> { enum { isInt = 0x80000000u }; };
template <class T> const char *tr() { return k(Traits<T>::isInt); }
int main() {
    Outer<1> a; Outer<4000000000LL> b; Outer<-9000000000LL> c;
    printf("%d %d %d\n", (int)(sizeof a - sizeof(void *)), (int)(sizeof b - sizeof(void *)), (int)sizeof c);
    printf("%d %d %d\n", a.in.on(), b.in.on(), c.in.on());
    printf("%d %d %d %d\n", a.which(Outer<1>::On), b.which(Outer<4000000000LL>::On), c.which(Outer<-9000000000LL>::Off), c.which(Outer<-9000000000LL>::On));
    printf("%s %s %s\n", a.kind(), b.kind(), c.kind());
    printf("%s %s %s %s\n", a.both(1), b.both(1), c.both(1.5), c.both(0));
    printf("%d %d %d\n", a.walk(), b.walk(), c.walk());
    printf("%lld %lld %lld\n", (long long)a.most(), (long long)b.most(), (long long)c.most());
    printf("%d %d %d\n", take<1>(Outer<1>::On), take<4000000000LL>(Outer<4000000000LL>::On), take<-9000000000LL>(Outer<-9000000000LL>::On));
    Der<4000000000LL> d; Der<5000000000LL> e; printf("%lld %lld %d %d\n", d.v(), e.v(), d.s(), e.s());
    printf("%d %d %llu %llu %s %s\n", Lim<int>::in(~0u), Lim<char>::in(256), Lim<int>::m(), Lim<char>::m(), Lim<int>::k1(), Lim<char>::k1());
    printf("%d %d\n", fact<3>(), fact<21>());
    printf("%d %d\n", hi<5>(), hi<4000000000u>());
    printf("%d %d\n", If<true>::yes, If<true>::no);
    printf("%s %s\n", tr<int>(), tr<char>());
    return 0;
}
