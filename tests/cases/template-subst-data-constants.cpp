// A class template's static data defined out of line over the class's own constants: an enumerator or a static const the class
// declares is found before any name outside it ([basic.lookup.unqual]/13), a value cast or wrapped as [conv.integral] says.
extern "C" int printf(const char *, ...);

enum { Count = 1000, Outside = 6 };
typedef short Half;

template <class T, unsigned U> struct S {
    enum { Count = 5, Over = U + 1 };
    enum Named { First = 11, Second = U * 2 };
    static const int step = 3;
    static int plain, over, folded, sized, outside, list[5];
    static T typed, named, cast, quotient;
    static double wrapped, mixed;
};
template <class T, unsigned U> int S<T, U>::plain = Count;
template <class T, unsigned U> int S<T, U>::over = Over * 10 + Count;
template <class T, unsigned U> int S<T, U>::folded = step + Count;
template <class T, unsigned U> int S<T, U>::sized = sizeof(Half) * 10 + sizeof(T);
template <class T, unsigned U> int S<T, U>::outside = Outside + 1;
template <class T, unsigned U> int S<T, U>::list[5] = { Count, Over + 1, step };
template <class T, unsigned U> T S<T, U>::typed = Count * 2;
template <class T, unsigned U> T S<T, U>::named = Second;
template <class T, unsigned U> T S<T, U>::cast = T(300);
template <class T, unsigned U> T S<T, U>::quotient = T(U) / 2;
template <class T, unsigned U> double S<T, U>::wrapped = 3 - U;
template <class T, unsigned U> double S<T, U>::mixed = U / 2 + 0.5;

// A member type of the name hides the one outside, in the definition as in the class.
template <class T> struct Hides { typedef T Half; static int size; };
template <class T> int Hides<T>::size = sizeof(Half);

struct Plain { typedef double Half; };
template <class T> struct FromBase : Plain { static int size; };
template <class T> int FromBase<T>::size = sizeof(Half);

template <class T> struct Dependent : T { static int count; };
template <class T> int Dependent<T>::count = Outside;

template <class T, unsigned U> void show() {
    typedef S<T, U> X;
    printf("%d %d %d %d %d\n", X::plain, X::over, X::folded, X::sized, X::outside);
    printf("%d %d %d %d\n", X::list[0], X::list[1], X::list[2], X::list[4]);
    printf("%d %d %d %g\n", static_cast<int>(X::typed), static_cast<int>(X::named), static_cast<int>(X::cast), static_cast<double>(X::quotient));
    printf("%.0f %g\n", X::wrapped, X::mixed);
}

int main() {
    show<int, 5u>();
    show<unsigned char, 2u>();
    show<double, 7u>();
    printf("%d %d %d %d\n", Hides<char>::size, Hides<int>::size, FromBase<int>::size, Dependent<Plain>::count);
    return 0;
}
