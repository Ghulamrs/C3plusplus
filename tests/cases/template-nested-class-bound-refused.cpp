// A nested class's array the binding gives a negative bound, [dcl.array]/1.
template <class T, int N> struct Grid { struct Cell { T v[N - 3]; }; Cell c; };

int main() {
    Grid<int, 5> a;
    Grid<int, 1> b;
    return (int)sizeof(a) + (int)sizeof(b);
}
