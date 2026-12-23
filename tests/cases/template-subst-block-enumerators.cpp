// A template body's own unnamed enumeration, its values over the parameters or the class's folded statics: each name of an
// enumerator is worth its `= e` under the instance's binding, [dcl.enum]/2, never the value the definition was read with.
extern "C" int printf(const char *, ...);

template <int N> int listed() { enum { A = N, B, C = A * 2 + B, D }; return A + B * 10 + C * 100 + D * 10000; }
template <int N> int nested() { enum { E = N }; { enum { E = N * 2 }; if (E > 6) return E; } return -E; }
template <int N> int beside() { int E = 5, r = 0; { enum { E = N }; r = E; } return r * 10 + E; }
template <int N> int tested() { enum { E = N > 3 && N < 9, F = -N, G = ~N }; return E * 1000 + F + G; }
int over(int) { return 1; }
int over(char) { return 2; }
template <int N> int passed() { enum { E = N }; return over(E) * 10 + static_cast<int>(sizeof(E)); }

// The class's own enumerator hidden, named and hidden by a definition's parameter name.
template <int N> struct Made {
    enum { k = N, q = 40 };
    int hiding() const { enum { k = N + 1, m }; return k * 100 + m; }
    int plain() const { return k; }
    int out() const;
    int other() const;
};
template <int k> int Made<k>::out() const { enum { z = 3 }; return z + 1; }
template <int M> int Made<M>::other() const { enum { z = M * 2 }; return z + k; }

// Over a static the class folds to another value for each argument.
template <class T> struct Sized {
    static const int N = sizeof(T) * 2;
    int one() const { enum { M = N + 1 }; return M; }
    int more() const { enum { M = N + 1, L, K = M * L - N }; return M + L * 100 + K * 10000; }
    int fixed() const { enum { M = 7 }; return M + N; }
    int chosen(int x) const { enum { M = N + 1 }; return x == M ? M : -M; }
};

void show(int a, int b, int c, int d, int e) { printf("%d %d %d %d %d\n", a, b, c, d, e); }
template <int N> void values() {
    Made<N> m;
    show(listed<N>(), nested<N>(), beside<N>(), tested<N>(), passed<N>());
    show(m.hiding(), m.plain(), m.out(), m.other(), 0);
}
template <class T> void sizes() {
    Sized<T> s;
    show(s.one(), s.more(), s.fixed(), s.chosen(3), s.chosen(17));
}

int main() {
    values<2>();
    values<4>();
    values<-7>();
    sizes<char>();
    sizes<short>();
    sizes<double>();
    return 0;
}
