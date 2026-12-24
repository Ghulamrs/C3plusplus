// cx-m87ao: `*out = v` in a template body where the class operator* gives declares `operator=(const V &)` beside
// `operator=(V &&)`, as std::back_insert_iterator does: a scalar lvalue takes the first, bound as a call's argument.
extern "C" int printf(const char *, ...);
struct Bag { int n; int last; };
struct Ins {
    Bag *b;
    Ins &operator*();
    Ins &operator=(const int &v);
    Ins &operator=(int &&v);
};
Ins &Ins::operator*() { return *this; }
Ins &Ins::operator=(const int &v) { b->n += v; b->last = 1; return *this; }
Ins &Ins::operator=(int &&v) { b->n += v * 10; b->last = 2; return *this; }
template <class O> void each(O o, const int *a, int n) { for (int i = 0; i < n; i++) *o = a[i]; }
template <class O> void one(O o, int v) { *o = v; }
template <class O> void moved(O o, int v) { *o = v + 1; }
int main() {
    int x[] = { 1, 2, 3 };
    Bag g = { 0, 0 };
    Ins in = { &g };
    each(in, x, 3);
    printf("%d %d\n", g.n, g.last);
    one(in, 4);
    printf("%d %d\n", g.n, g.last);
    moved(in, 1);
    printf("%d %d\n", g.n, g.last);
    return 0;
}
