// `enable_if<meta::IsSmall<T>::value, int>::type` as a return type: the condition a static member of a class template named with
// its namespace, two namespaces deep, and through a member type (`meta::Decay<T>::type::value`); clang chooses each overload.
#include <cstdio>

template <bool B, class T = void> struct enable_if {};
template <class T> struct enable_if<true, T> { typedef T type; };

namespace meta {
template <class T> struct IsSmall { static const bool value = sizeof(T) < 4; };
namespace deep {
template <class A, class B> struct Same { static const bool value = false; };
template <class A> struct Same<A, A> { static const bool value = true; };
}
template <class T> struct Decay { typedef IsSmall<T> type; };
template <class T> struct Decay<T *> { typedef deep::Same<T, T> type; };
}

template <class T> typename enable_if<meta::IsSmall<T>::value, int>::type weigh(T v) { return static_cast<int>(v) + 1; }
template <class T> typename enable_if<!meta::IsSmall<T>::value, int>::type weigh(T v) { return static_cast<int>(v) * 2; }

template <class A, class B> typename enable_if<meta::deep::Same<A, B>::value, A>::type join(A a, B b) { return a + b; }
template <class A, class B>
typename enable_if<!meta::deep::Same<A, B>::value && meta::IsSmall<B>::value, int>::type join(A, B) { return -1; }
template <class A, class B>
typename enable_if<!meta::deep::Same<A, B>::value && !meta::IsSmall<B>::value, int>::type join(A, B) { return -2; }

template <class T> typename enable_if<meta::Decay<T>::type::value, T>::type half(T v) { return v / 2; }
template <class T> typename enable_if<!meta::Decay<T>::type::value, T>::type half(T v) { return v / 4; }
template <class T> typename enable_if<meta::Decay<T *>::type::value, int>::type reach(T *p) { return *p + 3; }

template <class T> struct Scale {
    T by;
    template <class U> typename enable_if<meta::IsSmall<U>::value, T>::type small(U u) const { return by * u; }
    template <class U> typename enable_if<!meta::IsSmall<U>::value, T>::type large(U u) const { return by + static_cast<T>(u); }
};

template <class T> int both(T v) { return weigh(v) + half(v); }

int main() {
    short s = 40;
    int n = 40;
    std::printf("%d %d %d\n", weigh(s), weigh(n), weigh('a'));
    std::printf("%d %d %d\n", join(2, 3), join(2, 'c'), join('c', 2.5));
    std::printf("%d %d\n", static_cast<int>(half(s)), half(n));
    std::printf("%d %d\n", both(s), both(n));
    std::printf("%d\n", reach(&n));
    Scale<int> k = { 5 };
    std::printf("%d %d\n", k.small(s), k.large(2.5));
    return 0;
}
