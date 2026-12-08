// R5 (m8r5k8): a class template's constexpr member asked for a constant ahead of its batch - an array bound, a case label,
// an enumerator - its one return folded from the read under the binding; one over its parameter folds no constant and replays.
#include "lifetime.h"

template <int N> struct Fixed { static constexpr int size() { return N; } constexpr int twice() const { return N * 2; } };
template <class T> struct Width { static constexpr int bytes() { return sizeof(T); } static constexpr bool wide() { return sizeof(T) > 4; } };
template <class T, T V> struct Const { static constexpr T get() { return V; } };
template <int N> struct Plus { static constexpr int value() { return N + 1; } };
template <class T> struct Id { static constexpr T of(T v) { return v; } };

int main() {
    lfWatch();
    char a[Fixed<3>::size()];
    char b[Width<double>::bytes()];
    enum { E = Plus<6>::value(), W = Width<char>::wide() ? 1 : 2 };
    int c[Const<int, 5>::get()];
    char d[Id<int>::of(4)];
    switch (2) { case Fixed<2>::size(): printf("two\n"); break; default: printf("other\n"); }
    printf("%d %d %d %d %d %d\n", (int)sizeof a, (int)sizeof b, (int)E, (int)W, (int)(sizeof c / sizeof c[0]), (int)sizeof d);
    printf("%d %d %d\n", Fixed<7>::size(), Fixed<4>().twice(), (int)Const<unsigned char, 44>::get());
    return 0;
}
