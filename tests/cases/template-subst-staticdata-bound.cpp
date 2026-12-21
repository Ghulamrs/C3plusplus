// A class template's out-of-line static data definitions whose initialisers name the class's own parameters, and const
// members defined out of line: made under -templates=subst by the class door's binding, held against the replay by -check.
extern "C" int printf(const char *, ...);

template <class T, int N> struct Grid {
    static int cells;
    static T scale;
    static const int bytes;
    static const T unit;
    static int sizes[2];
    static const int folded = N + 1;
};
template <class T, int N> int Grid<T, N>::cells = N * 2;
template <class T, int N> T Grid<T, N>::scale = T(N) + 1;
template <class T, int N> const int Grid<T, N>::bytes = sizeof(T) * N;
template <class T, int N> const T Grid<T, N>::unit = T(3);
template <class T, int N> int Grid<T, N>::sizes[2] = {sizeof(T), N};
template <class T, int N> const int Grid<T, N>::folded;

int main() {
    printf("%d %d %d %d\n", Grid<int, 4>::cells, Grid<int, 4>::scale, Grid<int, 4>::bytes, Grid<int, 4>::unit);
    printf("%d %.2f %d %.2f\n", Grid<double, 3>::cells, Grid<double, 3>::scale, Grid<double, 3>::bytes, Grid<double, 3>::unit);
    printf("%d %d %d %d\n", Grid<short, 5>::sizes[0], Grid<short, 5>::sizes[1], Grid<short, 5>::folded, Grid<char, 2>::bytes);
    return 0;
}
