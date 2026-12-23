// The names in a class template's static data defined out of line (cx-m87p): the class's own, a fixed base's, then what each means
// where the definition is written, never where it is used; and a parameter a member hides is that member ([temp.local]/7, /8).
extern "C" int printf(const char *, ...);

struct Base { protected: enum { k = 3 }; typedef double X; static const int q = 8; };
template <class T> class Own : Base {
    enum { own = 5 };
    typedef short Y;
public:
    static int named, sized, value;
};
template <class T> int Own<T>::named = k + own;
template <class T> int Own<T>::sized = sizeof(X) * 100 + sizeof(Y) * 10 + q;
template <class T> int Own<T>::value = sizeof(own) + sizeof(T);

enum { k = 1 };
namespace n {
    enum { k = 2 };
    typedef char U;
    struct Wide { char c[24]; };
    enum Tone { Low = 7 };
    template <class T> struct S { static int near, far, size; static double mixed; static T made; };
    template <class T> int S<T>::near = k;
    template <class T> int S<T>::far = ::k;
    template <class T> int S<T>::size = sizeof(U) * 100 + sizeof(Wide) + sizeof(k);
    template <class T> double S<T>::mixed = Low + 0.5;
    template <class T> T S<T>::made = Low;
}
template <class T> int used() {
    enum { k = 9 };
    typedef double U;
    return n::S<T>::near + n::S<T>::size * 10 + static_cast<int>(U(k));
}

// Around the nested class too, its members the nearer ones.
template <int N> struct Outer {
    enum { a = 40, b = 50 };
    struct In { enum { b = 60 }; static int sum; };
};
template <int M> int Outer<M>::In::sum = a + b + M;

// A type parameter a member type hides, and a bound that a member constant is.
template <class T, int N> struct Hidden { typedef short U; static const int L = 3; static int size, list[3]; };
template <class U, int M> int Hidden<U, M>::size = sizeof(U) * 10 + M;
template <class T, int L> int Hidden<T, L>::list[L] = { L, L * 2, sizeof(T) };

int main() {
    printf("%d %d %d\n", Own<int>::named, Own<int>::sized, Own<char>::value);
    printf("%d %d %d %g %d\n", n::S<int>::near, n::S<int>::far, n::S<char>::size, n::S<int>::mixed, static_cast<int>(n::S<unsigned char>::made));
    printf("%d %d %d\n", used<short>(), Outer<2>::In::sum, Outer<5>::In::sum);
    printf("%d %d %d %d\n", Hidden<double, 6>::size, Hidden<char, 9>::list[0], Hidden<char, 9>::list[1], Hidden<char, 9>::list[2]);
    return 0;
}
