#include <cstdio>
int cpa = 0, mva = 0, cpc = 0, dt = 0, idx = 0;
struct Str { int id; Str(int x = 0) : id(x) {} Str(const Str &o) : id(o.id) { cpc++; } ~Str() { dt++; }
    Str &operator=(const Str &o) { id = o.id + 1; cpa++; return *this; } Str &operator=(Str &&o) { id = o.id + 1000; mva++; return *this; } Str &operator=(int x) { id = x * 7; return *this; } };
struct NoAssign { int v; }; struct Base { Str bs; int n; }; struct Der : Base { Str ds; };
struct Elem { Str symbol; NoAssign plain; Der der; Str arr[2]; Str *ptr; };
template <class T> struct Vec { T d[2]; const T &operator[](int i) const { idx++; return d[i]; } T &operator[](int i) { idx += 100; return d[i]; } Str get(int i) const { return d[i].symbol; } const Str &ref(int i) const { return d[i].symbol; } };
struct Rec { Vec<Elem> elems; Elem one; };
struct User {
    template <class R> void copy(const R &r, Elem &e, Elem &f) const {
        e.symbol = r.elems[0].symbol; e.plain = r.elems[1].plain; e.der = r.elems[1].der; e.der.bs = r.elems[0].der.ds; e.arr[1] = r.elems[1].arr[0]; *e.ptr = r.elems[0].symbol;
        f.symbol = r.elems.get(1); f.der.ds = r.elems.ref(1); f.arr[0] = r.one.symbol; f.symbol = f.symbol; f.der.bs = e.symbol = r.elems[1].symbol; f.arr[1] = r.elems[1].der.n;
        f.plain = r.one.plain; f.der.n = r.elems[0].der.n + r.elems[1].der.n;
    }
    template <class R> void mut(R &r, const Elem &e) const { r.elems[0].symbol = e.symbol; r.elems[1].der = e.der; r.one = r.elems[0]; r.elems[1].arr[1] = r.elems[0].arr[0] = e.arr[1]; }
};
int main() {
    int r[14], alive;
    {
        Rec rec; Str target(0); Elem e, f; e.ptr = &target; f.ptr = &target;
        rec.elems.d[0].symbol.id = 10; rec.elems.d[1].symbol.id = 20; rec.elems.d[0].plain.v = 1; rec.elems.d[1].plain.v = 2; rec.elems.d[0].der.ds.id = 30; rec.elems.d[1].der.bs.id = 40; rec.elems.d[1].der.ds.id = 50; rec.elems.d[0].der.n = 3; rec.elems.d[1].der.n = 4;
        rec.elems.d[1].arr[0].id = 60; rec.one.symbol.id = 70; rec.one.plain.v = 5;
        User u; u.copy(rec, e, f); int a1 = cpa, m1 = mva, i1 = idx; u.mut(rec, e);
        r[0] = e.symbol.id; r[1] = e.plain.v; r[2] = e.der.bs.id; r[3] = e.der.ds.id; r[4] = e.arr[1].id; r[5] = target.id; r[6] = f.symbol.id; r[7] = f.der.ds.id; r[8] = f.arr[0].id; r[9] = f.der.bs.id; r[10] = f.arr[1].id;
        r[11] = a1 * 100 + m1; r[12] = i1; r[13] = rec.one.symbol.id * 1000 + rec.elems.d[1].der.ds.id + rec.elems.d[1].arr[1].id;
    }
    alive = dt - cpc;
    for (int i = 0; i < 14; i++) std::printf("%d ", r[i]);
    std::printf("\n%d %d %d %d\n", cpa, mva, idx, alive);
    return 0;
}
