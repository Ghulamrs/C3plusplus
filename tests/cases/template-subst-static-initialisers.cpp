// A class template's static data members initialised in the class, [class.static.data]/3: by the size of what an overloaded static
// member returns ([expr.sizeof]/1, nothing evaluated), and by the class's own enumerator named through the class.
#include <cstdio>

struct Base { int b; };
struct Derived : Base { int d; };
struct Other { int o; };
struct Two { char c[2]; };
struct Three { char c[3]; };

int asked = 0;

template <class From, class To>
class Converts {
    static char test(To *);
    static Two test(...);
public:
    static const bool value = sizeof(test(static_cast<From *>(0))) == 1;
    static const unsigned size = sizeof(test(static_cast<From *>(0))) * 10 + sizeof(From);
    static const bool same = false;
};

template <class U>
struct Kind {
    static char pick(long);
    static Two pick(double);
    static Three &pick(const void *);
    static const int which = sizeof(pick(static_cast<U>(0)));
    static const int both = sizeof(pick(U(0))) + sizeof(pick(static_cast<const U *>(0))) * 10;
    static int count() { asked++; return which; }
};

template <class T, class U, bool = Converts<T, U>::value> struct Chosen { static int of() { return 1; } };
template <class T, class U> struct Chosen<T, U, false> { static int of() { return 0; } };

template <int N>
struct Named {
    enum { k = N, two = 2 };
    enum Level { low = N * 2, high = low + 5 };
    typedef Named<N> Self;
    static const int scaled = Named::k * 7;
    static const int through = Named<N>::k + Self::two;
    static const int level = Named::high - Named::low + N;
    struct In {
        enum { k = N * 100 };
        static const int inner = In::k + 1;
    };
    int sum() const { return scaled + through + level + In::inner; }
};

int main() {
    std::printf("%d %d %d\n", (int)Converts<Derived, Base>::value, (int)Converts<Base, Derived>::value, (int)Converts<Other, Base>::value);
    std::printf("%u %u\n", (unsigned)Converts<Derived, Base>::size, (unsigned)Converts<Other, Base>::size);
    std::printf("%d %d\n", (int)Converts<int, void>::value, (int)Converts<int, const int>::value);
    std::printf("%d %d %d\n", (int)Kind<long>::which, (int)Kind<double>::which, (int)Kind<const char *>::which);
    std::printf("%d %d\n", (int)Kind<long>::both, (int)Kind<double>::both);
    std::printf("%d %d\n", Kind<double>::count(), asked);
    std::printf("%d %d\n", Chosen<Derived, Base>::of(), Chosen<Other, Base>::of());
    Named<3> three;
    Named<-4> four;
    std::printf("%d %d %d %d\n", (int)Named<3>::scaled, (int)Named<3>::through, (int)Named<3>::level, (int)Named<3>::In::inner);
    std::printf("%d %d\n", three.sum(), four.sum());
    return 0;
}
