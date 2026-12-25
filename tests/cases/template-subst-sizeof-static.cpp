// `sizeof(X<T>::value)`, a static data member of a class over the parameters, and `sizeof(a[0])`, a row of a local array whose
// bounds are over them: the type as the binding's class declares the one, the length the binding gives the other.
extern "C" int printf(const char *, ...);

template <class T> struct Of { static const T value = 3; static const int number = 4; };
template <class T, T V> struct Const { static const T value = V; };
template <int N> struct Ten { char a[N + 10]; };
template <int... Ns> struct Count { static const int value = sizeof...(Ns); };

template <class T> int declared() { return (int)sizeof(Of<T>::value) * 10 + (int)sizeof(Of<T>::number); }
template <class T> int written() { return (int)sizeof(Const<T, 1>::value) * 10 + (int)sizeof(Const<T, T(1)>::value); }
template <int... Ns> int packed() { return (int)sizeof(Ten<Count<(Ns + 1)...>::value>); }
template <int N, int M> int rows() {
    int a[N][M * 2];
    a[N - 1][M] = 7;
    return (int)(sizeof(a) / sizeof(a[0])) * 1000 + (int)(sizeof(a[0]) / sizeof(a[0][0])) * 100 + (int)(sizeof(*a) / sizeof(int)) * 10 + a[N - 1][M];
}
template <class T, int N> int same() { T a[N][N + 1]; a[0][0] = T(1); return (int)sizeof(a[0]) * 10 + (int)a[0][0]; }

int main() {
    printf("%d %d %d\n", declared<char>(), declared<short>(), declared<long long>());
    printf("%d %d %d\n", written<char>(), written<int>(), packed<1, 2, 3>());
    printf("%d %d %d %d\n", rows<3, 2>(), rows<2, 4>(), same<short, 3>(), same<double, 1>());
    return 0;
}
