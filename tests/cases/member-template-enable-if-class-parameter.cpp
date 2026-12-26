// [temp.deduct]/8 among member templates: a signature the deduced arguments do not form leaves the call to the others, in a class
// template (the condition over its parameter and the member's own, in either order) and in an ordinary class.
#include <cstdio>
template <bool B, class T = void> struct enable_if {};
template <class T> struct enable_if<true, T> { typedef T type; };
template <class A, class B> struct Same { static const bool value = false; };
template <class A> struct Same<A, A> { static const bool value = true; };
template <class T> struct Scale {
    T by;
    template <class U> typename enable_if<!Same<T, U>::value, int>::type other(U) const { return 9; }
    template <class U> typename enable_if<Same<T, U>::value, int>::type other(U u) const { return by + u; }
    template <class U> typename enable_if<Same<U, T>::value == false, double>::type last(U u) { return u * 0.5; }
    template <class U> typename enable_if<Same<U, T>::value, double>::type last(U u) { return by - u; }
};
struct Plain {
    int k;
    template <class U> typename enable_if<!Same<int, U>::value, int>::type pick(U) const { return k; }
    template <class U> typename enable_if<Same<int, U>::value, int>::type pick(U u) const { return k * u; }
    template <class U> static typename enable_if<Same<U, char>::value, int>::type size(U) { return 1; }
    template <class U> static typename enable_if<Same<U, double>::value, int>::type size(U) { return 8; }
};
int main() {
    Scale<int> k = { 5 };
    Scale<double> d = { 2.5 };
    std::printf("%d %d\n", k.other('x'), k.other(2));
    std::printf("%d %d\n", d.other(1.5), d.other(1));
    std::printf("%g %g %g\n", k.last(3), k.last(3.0), d.last(0.25));
    Plain p = { 7 };
    std::printf("%d %d %d %d\n", p.pick('a'), p.pick(6), p.size('a'), Plain::size(0.5));
    return 0;
}
