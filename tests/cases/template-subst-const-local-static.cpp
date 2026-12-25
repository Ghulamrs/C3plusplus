// cx-m87aq: a const local made from a class's static constant or a cast to T, alone or mixed, is folded in a class template's
// value argument by the made body as a trial folds a signature's: each in its operands' own types.
extern "C" int printf(const char *, ...);
template <int N> struct Tag { enum { v = N * 2 }; static int g() { return N; } };
template <unsigned char N> struct U8 { enum { v = N }; };
template <class T> struct Meas { static const int s = sizeof(T); };
template <class T> struct Neg { static const int s = -static_cast<int>(sizeof(T)); };
template <class T> int scaled(T) { const int k = Meas<T>::s; return Tag<k * 2 + 1>::g() + Tag<k>::v; }
template <class T> int mixed(T) { const int k = static_cast<T>(-1) < 0; const int m = Meas<T>::s + k; return Tag<m>::v + U8<m * 20>::v; }
template <class T> int negated(T) { const int k = Neg<T>::s; return Tag<k + 9>::v + Tag<-k>::g(); }
template <class T> int compared(T) { const int k = sizeof(T); return Tag<(k - 5 < 0)>::v; }
int main() {
    printf("%d %d\n", scaled(1), scaled(1.5));
    printf("%d %d\n", mixed(1), mixed(static_cast<unsigned char>(1)));
    printf("%d %d\n", negated(1), negated(1.5));
    printf("%d %d\n", compared(1), compared(1.5));
    return 0;
}
