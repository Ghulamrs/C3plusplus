// A class template's named enumeration over its parameters beside a member template: its enumerators, its type in the template's
// signature and body, a member of it and a function giving it.
extern "C" int printf(const char *, ...);
template <int N> struct Gate {
    enum Mode { Off, On = N, Past };
    Mode now;
    Gate() : now(Off) {}
    Mode turn() { now = now == Off ? On : Off; return now; }
    template <class U> int with(U u, Mode m) const { return static_cast<int>(sizeof(U)) * 100 + m * 10 + (u > 0 ? Past : Off); }
    template <class U> Mode chosen(U u) const { return u ? On : Off; }
    bool on() const { return now == On; }
};
template <int N> void show() {
    Gate<N> g;
    const int first = g.turn();
    const bool was = g.on();
    printf("%d %d %d %d %d\n", first, was, g.with('a', Gate<N>::On), g.with(-1, g.now), g.chosen(0.5) + g.chosen(0));
    g.turn();
    printf("%d %d\n", g.on(), static_cast<int>(Gate<N>::Past));
}
int main() {
    show<4>();
    show<7>();
    return 0;
}
