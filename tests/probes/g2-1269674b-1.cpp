#include <cstdio>
struct Elems { int n; };
struct Guard { Elems elements; int g; };
struct Copier {
    int bias;
    template <class R> int get(const R &r) const { return r.n + bias; }
    template <class R> void copyElems(const R &r, Elems &out) const { out.n = r.n + bias; }
    template <class R> void viaThis(const R &r, Guard &out) const {
        this->copyElems(r.elements, out.elements);
        out.g = this->get(r.elements) * 2;
    }
    template <class R> void viaOther(const R &r, Guard &out, const Copier &o) const {
        o.copyElems(r.elements, out.elements);
        out.g = (&o)->get(r.elements) + get(r.elements);
    }
    template <class R> void viaExplicit(const R &r, Guard &out) const {
        copyElems<Elems>(r.elements, out.elements);
        out.g = get<Elems>(r.elements) + r.g;
    }
};
template <class C> struct Wrap {
    C c;
    template <class R> int one(const R &r) const { return r.n * 2; }
    template <class R> int two(const R &r) const { return one(r.elements) + c.get(r.elements); }
};
int main() {
    Copier c; c.bias = 3;
    Copier d; d.bias = 10;
    Guard raw; raw.elements.n = 1; raw.g = 7;
    Guard a, b, e;
    c.viaThis(raw, a);
    c.viaOther(raw, b, d);
    c.viaExplicit(raw, e);
    Wrap<Copier> w; w.c = d;
    std::printf("%d %d %d %d %d %d %d\n", a.elements.n, a.g, b.elements.n, b.g, e.elements.n, e.g, w.two(raw));
    return 0;
}
