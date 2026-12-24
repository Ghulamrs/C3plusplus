// [dcl.constexpr]/4: a constexpr constructor initialises every member and base; each way of doing it is taken,
// and a class template's that leaves one out is only no constant constructor (/6).
extern "C" int printf(const char *, ...);

struct Empty {};
struct Set { int v; constexpr Set() : v(4) {} constexpr Set(int x) : v(x) {} };

struct Named { int a, b; constexpr Named(int x) : a(x), b() {} };
struct Own { int a = 7, b; constexpr Own(int x) : b(x) {} };
struct Based : Set, Empty { int c; constexpr Based(int x) : c(x) {} };
struct Bare { int v; int w[2]; };
struct Zeroed : Empty, Bare { int c; constexpr Zeroed(int x) : Bare(), c(x) {} };
struct Held { Set s; int c; constexpr Held(int x) : c(x) {} };
struct Either { int a; union { int b; char c; }; constexpr Either(int x) : a(x), b(x + 1) {} };
struct Delegates { int a, b; constexpr Delegates(int x, int y) : a(x), b(y) {} constexpr Delegates(int x) : Delegates(x, 9) {} };
union Whole { int a; char c; constexpr Whole(int x) : a(x) {} };
struct Padded { int a : 4; int : 4; int b; constexpr Padded(int x) : a(x), b(x) {} };

template <class T> struct Loose { T a, b; constexpr Loose(T x) : a(x) {} };
template <class T> struct Tight { T a, b; constexpr Tight(T x) : a(x), b(x + 1) {} };

constexpr Named named(3);
constexpr Own own(5);
constexpr Based based(6);
constexpr Zeroed zeroed(15);
constexpr Held held(8);
constexpr Either either(10);
constexpr Delegates delegates(11);
constexpr Tight<int> tight(12);

int main() {
    Whole whole(13);
    Padded padded(2);
    Loose<int> loose(14);
    printf("%d %d %d %d\n", named.a, named.b, own.a, own.b);
    printf("%d %d %d %d\n", based.v, based.c, held.s.v, held.c);
    printf("%d %d %d %d\n", either.a, either.b, delegates.a, delegates.b);
    printf("%d %d %d %d %d %d\n", tight.a, tight.b, whole.a, padded.a, padded.b, loose.a);
    printf("%d %d %d\n", zeroed.v, zeroed.w[1], zeroed.c);
    return 0;
}
