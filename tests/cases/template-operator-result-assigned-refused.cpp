// `c = a + b` under a binding whose operator+ returns a class nothing assigns to c: refused at the instantiation.
struct Other {
    int v;
};
struct Vec {
    int x, y;
    Other operator+(const Vec &o) const;
};
Other Vec::operator+(const Vec &o) const {
    Other r;
    r.v = x + o.x;
    return r;
}

template <class T>
T add(const T &a, const T &b) {
    T c;
    c = a + b;
    return c;
}

int main() {
    Vec a, b;
    a.x = a.y = b.x = b.y = 1;
    return add(a, b).x;
}
