// A call whose written template arguments alone are over the parameters - `f<T>()`, `f<N>()`, `f<T>(3)` - in a function's, a
// member's and a constructor template's body: the binding's specialization ([temp.dep.expr]/3).
extern "C" int printf(const char *, ...);

template <class T> int width() { typedef T X; return (int)sizeof(X); }
template <int N> int times(int k) { return N * k; }
template <class T> T from(int n) { return static_cast<T>(n / 2.0); }
template <class T> int rank(int) { return 1; }
template <class T> int rank(double) { return (int)sizeof(T) + 1; }

template <class T, int N> int plain(T t) { return width<T>() * 100 + times<N>(3) + (int)t; }
template <class T> int halved(T) { return (int)(from<T>(7) * 10); }
template <class T> int ranked(T) { return rank<T>(1) * 10 + rank<T>(1.0); }
template <class T> struct Member {
    T t;
    int own() const { return width<T>() + (int)t; }
};
template <class T> struct Built {
    int v;
    template <class U> Built(U u) : v((int)u + width<U>() * 10 + width<T>()) {}
};

template <class T> void all(T t) {
    printf("%d %d %d\n", plain<T, 4>(t), halved(t), ranked(t));
}

int main() {
    all('\2');
    all(5);
    all(2.5);
    Member<char> c;
    Member<double> d;
    c.t = 1;
    d.t = 2.5;
    Built<int> i((short)3);
    Built<char> j(4.0);
    printf("%d %d %d %d\n", c.own(), d.own(), i.v, j.v);
    return 0;
}
