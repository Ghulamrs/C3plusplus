#include <cstdio>
template <bool B, class T = void> struct enable_if {};
template <class T> struct enable_if<true, T> { typedef T type; };
template <class A, class B> struct Same { static const bool value = false; };
template <class A> struct Same<A, A> { static const bool value = true; };
template <class T> struct Scale {
    T by;
    template <class U> typename enable_if<!Same<T, U>::value, int>::type other(U) const { return 9; }
    template <class U> typename enable_if<Same<T, U>::value, int>::type other(U u) const { return by + u; }
};
int main() {
    Scale<int> k = { 5 };
    std::printf("%d %d\n", k.other('x'), k.other(2));
    return 0;
}
