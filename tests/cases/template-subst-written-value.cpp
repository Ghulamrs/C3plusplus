// A class template-id that writes a value beside the parameters (`Arr<T, 4>`) in a function's parameters and results, a member's
// locals and casts: the value is the program's, and one a constant over the parameters gives is the binding's.
extern "C" int printf(const char *, ...);

template <class T, int N> struct Arr {
    T a[N];
    int size() const { return N; }
    T &at(int i) { return a[i]; }
};
template <bool B, class T> struct Pick { typedef T type; static const int value = 1; };
template <class T> struct Pick<false, T> { typedef char type; static const int value = 0; };

template <class T> int sum(const Arr<T, 4> &a) { int s = 0; for (int i = 0; i < a.size(); i++) s += (int)a.a[i]; return s; }
template <class T> int fill(Arr<T, 4> *a, T v) { for (int i = 0; i < 4; i++) a->a[i] = v; return (int)sizeof(a->a) * 10 + (int)sizeof(a->a[0]); }
template <class T> int local(T v) {
    Arr<T, 3> a;
    for (int i = 0; i < 3; i++) a.a[i] = v;
    return (int)a.a[2] + a.size() + (int)sizeof(Arr<T, 5>) + (int)sizeof(a);
}
template <class T> int waiting(T v) {
    const int k = sizeof(T);
    Arr<T, k> a;
    a.a[k - 1] = v;
    Arr<T, 1> one;
    one.a[0] = v;
    return a.size() * 100 + one.size() + (int)a.a[k - 1];
}
template <class T> int picked(T v) {
    typename Pick<true, T>::type w = v;
    typename Pick<false, T>::type c = 'c';
    return (int)sizeof(w) * 10 + (int)sizeof(c) + Pick<true, T>::value;
}

template <class T> struct Holder {
    int inside() const { Arr<T, 2> a; Arr<T, 5> *p = 0; return a.size() * 100 + (int)sizeof(*p) + (int)sizeof(Arr<T, 3>); }
};

template <class T> int all(T v) {
    Arr<T, 4> a;
    const int n = fill(&a, v);
    printf("%d %d %d %d\n", n, sum(a), local(v), waiting(v));
    printf("%d\n", picked(v));
    return n;
}

int main() {
    all('a');
    all((short)7);
    all(9);
    all(2.5);
    Holder<char> c;
    Holder<double> d;
    printf("%d %d\n", c.inside(), d.inside());
    return 0;
}
