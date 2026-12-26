// A block's constants over the parameters - an unnamed enumeration's enumerator, a const int - in an array's bound and in the type
// `sizeof` measures, in functions, members and lambdas: each has the binding's value ([temp.dep.constexpr]/2).
extern "C" int printf(const char *, ...);

template <class T> int plain(T) { enum { E = sizeof(T) }; int x[E + 1] = { 3 }; return static_cast<int>(sizeof x / sizeof x[0]) + x[0]; }
template <class T> int measured(T) { enum { E = sizeof(T) }; return static_cast<int>(sizeof(char[E + 2])) + static_cast<int>(sizeof(int[E])) * 100; }
template <class T> int rows(T) { enum { E = sizeof(T), F }; return static_cast<int>(sizeof(short[2][E])) + static_cast<int>(sizeof(char[F][3])) * 100 + static_cast<int>(sizeof(T[E])) * 10000; }
template <class T> int constant(T) { const int k = sizeof(T); return static_cast<int>(sizeof(int[k * 2]) / sizeof(int)); }
template <class T> int within(T) { const int k = sizeof(T); int a[sizeof(char[k + 1])] = { 4 }; return a[0] + static_cast<int>(sizeof a); }
template <class T> int counted(T) { const int k = sizeof(T); enum { E = sizeof(int[k]) }; return E; }
template <class T> int lambda(T) { const int k = sizeof(T); return [](int x) { return x + static_cast<int>(sizeof(char[k + 1])); }(3); }
template <class T> int filled(T t) {
    enum { Room = sizeof(T) * 2 };
    T all[Room];
    for (int i = 0; i < Room; i++) all[i] = t;
    int s = 0;
    for (int i = 0; i < Room; i++) s += static_cast<int>(all[i]);
    return s;
}
template <int N> int both() { enum { E = N * 2 }; return static_cast<int>(sizeof(char[N + 1])) + static_cast<int>(sizeof(char[E])) * 10 + static_cast<int>(sizeof(char[N])) * 1000; }

template <class T> struct Held {
    enum { e = sizeof(T) };
    int own() const { return static_cast<int>(sizeof(char[e + 1])); }
    int block() const { enum { E = sizeof(T) + 1 }; char a[E]; a[E - 1] = 5; return static_cast<int>(sizeof a) * 10 + a[E - 1] + static_cast<int>(sizeof(char[E * 2])) * 1000; }
};

#define THREE(f) printf(#f " %d %d %d\n", f('a'), f(1), f(1.5))
int main() {
    THREE(plain); THREE(measured); THREE(rows); THREE(constant); THREE(within); THREE(counted); THREE(lambda); THREE(filled);
    printf("%d %d\n", both<3>(), both<20>());
    Held<char> c;
    Held<double> d;
    printf("%d %d %d %d\n", c.own(), d.own(), c.block(), d.block());
    return 0;
}
