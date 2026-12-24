// A class template's static data defined out of line from a qualified name, a cast to a type the class names, a string literal, an
// enumerator in arithmetic, or of a constexpr member defined again (cx-m87ag): each what it means where the definition is written.
extern "C" int printf(const char *, ...);

enum { k = 1 };
enum Tone { Low = 7, High = -3 };
struct A { enum { k = 2, only = 20 }; static const int s = 12; typedef short T; };
struct B { enum { k = 3 }; enum Tint { Red = 5 }; };
namespace n {
    enum { k = 4 };
    struct C { enum { k = 5 }; };
    namespace deep { enum { k = 6 }; }
}

template <class X> struct Based : A, B { static int a, b, s, tint; static double half; };
template <class X> int Based<X>::a = A::k * 10 + sizeof(X);
template <class X> int Based<X>::b = B::k;
template <class X> int Based<X>::s = A::s - A::only;
template <class X> int Based<X>::tint = B::Red + 1;
template <class X> double Based<X>::half = High * 0.5;

namespace n {
    template <int N> struct Spaced { static int outer, inner, cls, low; static long all; };
    template <int N> int Spaced<N>::outer = ::k + N;
    template <int N> int Spaced<N>::inner = deep::k * n::k;
    template <int N> int Spaced<N>::cls = C::k - n::C::k * 2;
    template <int N> int Spaced<N>::low = Low * N - -High;
    template <int N> long Spaced<N>::all = (::k + deep::k) * N;
}

// `A` is the class's own here, and `T` too: what the class says, not what stands outside.
typedef double T;
template <int N> struct Owned { struct A { enum { k = N * 100 }; }; typedef char T; static int own, cast; };
template <int N> int Owned<N>::own = A::k;
template <int N> int Owned<N>::cast = (T)65 + 0;
template <class X> struct Cast : A { static int c; static X d; };
template <class X> int Cast<X>::c = k + (T)3;
template <class X> X Cast<X>::d = (T)9;

template <class X> struct Text {
    static const char *s;
    static const char *const fixed;
    static const char *joined;
    static char held[4], wide[6];
    static constexpr int size = sizeof(X);
    static constexpr double part = 0.25;
};
template <class X> const char *Text<X>::s = "abc";
template <class X> const char *const Text<X>::fixed = "x\0y";
template <class X> const char *Text<X>::joined = "one" " " "two";
template <class X> char Text<X>::held[4] = "abc";
template <class X> char Text<X>::wide[6] = "de";
template <class X> constexpr int Text<X>::size;
template <class X> constexpr double Text<X>::part;

int main() {
    printf("%d %d %d %d %g\n", Based<char>::a, Based<char>::b, Based<int>::s, Based<int>::tint, Based<int>::half);
    typedef n::Spaced<3> S;
    printf("%d %d %d %d %d\n", S::outer, S::inner, S::cls, S::low, static_cast<int>(S::all));
    printf("%d %d %d %d\n", Owned<2>::own, Owned<2>::cast, Cast<int>::c, static_cast<int>(Cast<long>::d));
    Text<int>::held[0] = 'A';
    printf("%s %s %d %s %s %s %s\n", Text<int>::s, Text<int>::fixed, Text<int>::fixed[2], Text<int>::joined, Text<int>::held, Text<char>::held, Text<int>::wide);
    const double *q = &Text<short>::part;
    printf("%d %g %d\n", Text<short>::size, *q, Text<int>::wide[5]);
    return 0;
}
