#include <cstdio>

struct Elems {
    int n;
};

struct Guard {
    Elems elements;
    int g;
};

struct Copier {
    int bias;
    template <class R> void copyElems(const R &r, Elems &out) const { out.n = r.n + bias; }
    template <class R> void copyGuard(const R &r, Guard &out) const {
        copyElems(r.elements, out.elements);
        out.g = r.g;
    }
    int both(const Guard &raw) const {
        Guard o;
        copyGuard(raw, o);
        return o.g * 10 + o.elements.n;
    }
};

int main() {
    Copier c;
    c.bias = 3;
    Guard raw;
    raw.elements.n = 1;
    raw.g = 7;
    std::printf("%d\n", c.both(raw));
    return 0;
}
