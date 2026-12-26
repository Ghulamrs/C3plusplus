// `B<N>::In::own`, an enumerator of a class nested in one over the parameter, named from outside ([temp.dep.constexpr]/2).
#include <cstdio>
template <int N> struct B {
    enum { k = N };
    struct In { enum { own = N + 1, twice = N * 2 }; struct Deep { enum { d = N * 100 }; }; };
};
template <class T> struct Size { struct Of { enum { value = sizeof(T), wide = sizeof(T) > 2 }; }; };
template <int N> int outside() { return B<N>::k + B<N>::In::own; }
template <int N> int deep() { return B<N>::In::Deep::d + B<N>::In::twice; }
template <class T> int size() { return Size<T>::Of::value * 10 + Size<T>::Of::wide; }
template <class T> int chosen(int x) { return x > Size<T>::Of::value ? x : -Size<T>::Of::value; }
int main() {
    std::printf("%d %d\n", outside<4>(), outside<9>());
    std::printf("%d %d\n", deep<4>(), deep<9>());
    std::printf("%d %d\n", size<char>(), size<int>());
    std::printf("%d %d\n", chosen<int>(3), chosen<short>(3));
    return 0;
}
