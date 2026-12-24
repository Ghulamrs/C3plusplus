// cx-m87ao: `*it = v` in a template body, operator* giving a class's lvalue and v a scalar: that class's operator=(int),
// chosen as the read chooses it - an output iterator that is its own element, and an iterator over another class.
extern "C" int printf(const char *, ...);
struct Sum { int n; };
struct Out {
    Sum *s;
    Out &operator*();
    Out &operator=(int v);
    Out &operator++();
};
Out &Out::operator*() { return *this; }
Out &Out::operator=(int v) { s->n += v; return *this; }
Out &Out::operator++() { s->n *= 2; return *this; }
struct Cell {
    int v;
    Cell &operator=(int x);
};
Cell &Cell::operator=(int x) { v = x + 100; return *this; }
struct At {
    Cell *c;
    Cell &operator*() const;
};
Cell &At::operator*() const { return *c; }
template <class O> void fill(O o, const int *a, int n) { for (int i = 0; i < n; i++) { *o = a[i]; ++o; } }
template <class O> void put(O &o, int v) { *o = v; (*o) = v + 1; }
template <class I> int set(const I &it, int v) { *it = v; return v * 2; }
template <class I> void copied(I it, const int *from) { *it = *from; }
int main() {
    int x[] = { 1, 2, 3 };
    Sum s = { 0 };
    Out o = { &s };
    fill(o, x, 3);
    printf("%d\n", s.n);
    put(o, 5);
    printf("%d\n", s.n);
    Cell c = { 0 };
    At at = { &c };
    const int r = set(at, 7);
    printf("%d %d\n", r, c.v);
    copied(at, x + 2);
    copied(o, x + 1);
    printf("%d %d\n", c.v, s.n);
    return 0;
}
