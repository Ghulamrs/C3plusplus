// An ordinary class's member template over a value pack of its own: expanded in a braced list and a call, counted by
// `sizeof...`, of another integer type, and empty.
extern "C" int printf(const char *, ...);

int add() { return 0; }
int add(int a) { return a; }
int add(int a, int b) { return a * 10 + b; }

struct Held {
    int base;
    template <int... Ns> int sum() const { int a[] = { base, Ns... }; int s = 0; for (int i = 0; i <= (int)sizeof...(Ns); i++) s += a[i]; return s; }
    template <int... Ns> static int count() { return sizeof...(Ns); }
    template <int... Ns> int call() { return add(Ns...) + base; }
    template <char... Cs> static char last(char c) { char t[] = { c, Cs... }; return t[sizeof...(Cs)]; }
};

int main() {
    Held h = { 100 };
    printf("%d %d %d\n", h.sum<1, 2, 3>(), h.sum<>(), h.sum<-7>());
    printf("%d %d\n", Held::count<4, 5>(), Held::count<>());
    printf("%d %d %d\n", h.call<>(), h.call<6>(), h.call<7, 8>());
    printf("%c %c\n", Held::last<'x', 'y'>('a'), Held::last<>('b'));
    return 0;
}
