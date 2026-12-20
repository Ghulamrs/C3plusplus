#include <cstdio>
int calls = 0;
template <class T> struct Seq {
    T d[4]; int n;
    const T &operator[](int i) const { calls++; return d[i]; }
    T &operator[](int i) { calls += 100; return d[i]; }
};
template <class T> struct Der : Seq<T> { int extra; };
template <class T> bool eq(const Seq<T> &a, const Seq<T> &b) { for (int i = 0; i < a.n; i++) if (a[i] != b[i]) return false; return true; }
template <class T> bool eqm(Seq<T> &a, Seq<T> &b) { for (int i = 0; i < a.n; i++) if (!(a[i] == b[i])) return false; return true; }
template <class T> bool eqp(const Seq<T> *a, const Seq<T> *b) { return (*a)[0] == (*b)[0] && a->operator[](1) == (*b)[1]; }
template <class T> T dot(const Seq<T> &a, const Seq<T> &b) { T s = T(); for (int i = 0; i < a.n; i++) s += a[i] * b[i]; return s; }
template <class T> int ptrs(const Seq<T *> &a, const Seq<T *> &b) { return (a[0] == b[0]) + (a[1] < b[1]) * 2 + (a[1] - a[0] == 1) * 4 + (*a[1] == *b[0]) * 8; }
int main() {
    Seq<int> a = {{1, 2, 3, 4}, 4}, b = {{1, 2, 3, 5}, 4};
    Der<short> c, d; c.n = d.n = 2; c.d[0] = d.d[0] = 3; c.d[1] = 1; d.d[1] = 1;
    Seq<double> x = {{0.5, 2}, 2}, y = {{4, 0.25}, 2};
    int arr[3] = {7, 7, 9};
    Seq<int *> p = {{arr, arr + 1}, 2}, q = {{arr, arr + 2}, 2};
    printf("%d %d %d %d %d\n", eq(a, b), eq(a, a), eqm(a, b), eqm(c, d), eqp(&a, &b));
    printf("%d %g %d %d\n", dot(a, b), dot(x, y), dot<short>(c, d), ptrs(p, q));
    printf("%d\n", calls);
    return 0;
}
