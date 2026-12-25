// `enable_if<IsPtr<T>::value, int>::type` as a return type: the condition a static member of a class template over T, bare, negated,
// joined, from a namespace and through a member type; the name each specialization links by is clang's.
#include <cstdio>

template <bool B, class T = void> struct enable_if {};
template <class T> struct enable_if<true, T> { typedef T type; };
template <class T> struct IsPtr { static const bool value = false; typedef IsPtr type; };
template <class T> struct IsPtr<T *> { static const bool value = true; typedef IsPtr type; };
namespace traits {
template <class T> struct IsWide { static const bool value = false; };
template <> struct IsWide<double> { static const bool value = true; };
template <class A, class B> struct Same { static const bool value = false; };
template <class A> struct Same<A, A> { static const bool value = true; };
}

template <class T> typename enable_if<IsPtr<T>::value, int>::type kind(T p) { return p ? *p : -1; }
template <class T> typename enable_if<!IsPtr<T>::value, int>::type kind(T v) { return static_cast<int>(v) + 100; }

template <class T> typename enable_if<traits::IsWide<T>::value, const char *>::type size(T) { return "wide"; }
template <class T> typename enable_if<!traits::IsWide<T>::value, const char *>::type size(T) { return "narrow"; }

template <class A, class B>
typename enable_if<traits::Same<A, B>::value && !IsPtr<A>::value, A>::type sum(A a, B b) { return a + b; }
template <class A, class B>
typename enable_if<!traits::Same<A, B>::value, int>::type sum(A, B) { return -7; }

template <class T> typename enable_if<IsPtr<T>::type::value>::type clear(T p) { *p = 0; }

template <class T> struct Holder {
    T v;
    template <class U> typename enable_if<IsPtr<U>::value, T>::type read(U p) const { return v + *p; }
    template <class U> typename enable_if<!IsPtr<U>::value, T>::type less(U u) const { return v - u; }
};

template <class T> int twice(T v) { return kind(v) + kind(&v); }

int main() {
    int a = 6;
    int *none = 0;
    std::printf("%d %d %d\n", kind(&a), kind(a), kind(none));
    std::printf("%s %s\n", size(2.5), size('c'));
    std::printf("%d %d\n", sum(2, 3), sum(2, 'c'));
    std::printf("%d\n", twice(4));
    Holder<int> h = { 10 };
    std::printf("%d %d\n", h.read(&a), h.less(a));
    clear(&a);
    std::printf("%d\n", a);
    return 0;
}
