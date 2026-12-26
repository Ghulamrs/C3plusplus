// A class nested in a class template with an array over the template's parameters: over the value one, over `sizeof(T)`, with two
// dimensions, two classes deep, and beside a member of the same name whose bound is another.
extern "C" int printf(const char *, ...);

template <class T, int N> struct Grid {
    struct Cell { T v[N + 1]; T last() const { return v[N]; } int room() const { return (int)(sizeof(v) / sizeof(T)); } };
    struct Raw { unsigned char bytes[sizeof(T) * 2]; int at; };
    struct Deep {
        struct Pair { T v[N * 2][3]; int tail; };
        Pair p;
        int v[N];
    };
    Cell cells[2];
    T v[N - 1];
    Cell &at(int i) { return cells[i]; }
    T sum(int i) const { T s = T(); for (int k = 0; k <= N; k++) s = s + cells[i].v[k]; return s; }
    int raw() const { return (int)(sizeof(Raw) / sizeof(int)) * 100 + (int)(sizeof(Deep) / sizeof(T)); }
    int deep(int x) { Deep d; d.p.v[N][2] = T(x); d.p.tail = 7; d.v[N - 1] = 4; return (int)d.p.v[N][2] * 100 + d.p.tail * 10 + d.v[N - 1]; }
};

template <class T, int N> struct Own {
    static const int K = 2;
    struct In { static const int K = 5; T v[K + N]; int n; };
    int size() const { return (int)(sizeof(In) / sizeof(int)); }
};

int main() {
    Grid<short, 2> g;
    Grid<int, 3> h;
    for (int i = 0; i < 2; i++) {
        for (int k = 0; k < 3; k++) g.at(i).v[k] = (short)(i * 10 + k);
        for (int k = 0; k < 4; k++) h.at(i).v[k] = i * 100 + k;
    }
    h.v[1] = 6;
    g.v[0] = 5;
    printf("%d %d %d %d\n", g.sum(1), g.at(1).last(), h.sum(1), h.at(0).last());
    printf("%d %d %d %d\n", g.at(0).room(), h.at(0).room(), h.v[1], g.v[0]);
    printf("%d %d %d %d\n", g.raw(), h.raw(), g.deep(3), h.deep(8));
    printf("%d %d\n", (int)(sizeof(g) / sizeof(short)), (int)(sizeof(h) / sizeof(int)));
    Own<int, 4> o;
    printf("%d\n", o.size());
    return 0;
}
