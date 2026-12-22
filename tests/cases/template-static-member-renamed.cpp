// A static data member defined with its own names for the class's parameters: `template <class U> int S<U>::n` is the member of
// `template <class T> struct S` ([temp.class]/3); a class name the definition does not use again means what it means outside.
#include <cstdio>
typedef short T;
template <class T> struct S { static int n; static T m; static int size; };
template <class U> int S<U>::n = 4;
template <class V> V S<V>::m = 7;
template <class W> int S<W>::size = sizeof(T) * 10 + sizeof(W);
template <class A, int N> struct Arr { static A many[N]; static int count; };
template <class B, int M> B Arr<B, M>::many[M] = { 1, 2 };
template <class B, int M> int Arr<B, M>::count = M + 1;
template <class A, class B> struct Two { static int first, second; };
template <class B, class A> int Two<B, A>::first = sizeof(B);
template <class B, class A> int Two<B, A>::second = sizeof(A);
int main() {
    S<int>::n++;
    std::printf("%d %d %d %c\n", S<int>::n, S<char>::n, S<int>::m, S<char>::m + 'A');
    std::printf("%d %d\n", S<char>::size, S<int>::size);
    std::printf("%d %d %d %d\n", Arr<int, 3>::many[0], Arr<int, 3>::many[1], Arr<int, 3>::many[2], Arr<char, 5>::count);
    std::printf("%d %d\n", Two<char, int>::first, Two<char, int>::second);
    return 0;
}
