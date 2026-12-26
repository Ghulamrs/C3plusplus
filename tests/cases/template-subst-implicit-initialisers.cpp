// A class template with member initialisers and no constructor written, each made from the template's read under -templates=subst: `= {}` and
// braces, arrays, a class member from an expression, a nested class's, a base's, a partial specialization's, a pack's, beside a member with a destructor.
extern "C" int printf(const char *, ...);

struct Mark {
    int id;
    Mark() : id(1) {}
    explicit Mark(int n);
    Mark(const Mark &o);
};
Mark::Mark(int n) : id(n) {}
Mark::Mark(const Mark &o) : id(o.id) {}

struct Held {
    int id;
    Held();
    ~Held();
};
Held::Held() : id(9) { printf("held\n"); }
Held::~Held() { printf("let go\n"); }

static int counted = 0;
int next(int by) { counted += by; return counted; }
template <class T> T doubled(T v) { return v + v; }

template <class T, int N> struct Plain {
    T low = T(N);
    int width = N * 2;
    T none = {};
    T braced{T(N)};
    int fits{N};
    const T *nowhere = nullptr;
    T twice = doubled(T(N));
    int order = next(N);
};

template <class T, int N> struct Rows {
    int plain[3] = {1, 2, 3};
    T own[N] = {T(4), T(5)};
    int zero[2] = {};
    enum Kind { First = N, Second };
    Kind kind = Second;
};

template <class T> struct Classed {
    Mark built = Mark(sizeof(T) > 4 ? 5 : 6);
    Mark left;
    T after = T(7);
};

template <class T> struct Guarded {
    Held first;
    T value = T(2);
    int wide = sizeof(T) == 1;
};

template <class T> struct Outer {
    struct Part {
        T part = T(sizeof(T));
        int times{3};
        T sum() const { return part * T(times); }
    };
    Part a;
    T b = T(1);
};

template <class T, int N> struct Derived : Plain<T, N> { T own = T(N + 1); };
template <class T> struct Table {
    virtual int kind() const { return int(tag); }
    virtual ~Table() {}
    T tag = T(65);
};

template <class T> struct Pick { int which = 1; };
template <class T> struct Pick<T *> { int which = sizeof(T) + 10; T *at = 0; };
template <class... Ts> struct Pack { int count = sizeof...(Ts); };

int main() {
    Plain<short, 3> p;
    Plain<double, 4> q;
    printf("%d %d %d %d %d %d %d %d\n", p.low, p.width, p.none, p.braced, p.fits, p.nowhere == nullptr, p.twice, p.order);
    printf("%.1f %d %.1f %.1f %d %d %.1f %d\n", q.low, q.width, q.none, q.braced, q.fits, q.nowhere == nullptr, q.twice, q.order);
    Rows<int, 2> r;
    Rows<float, 4> f;
    printf("%d %d %d %d %d\n", r.plain[2], r.own[0], r.own[1], r.zero[1], r.kind);
    printf("%.1f %.1f %.1f %d\n", f.own[1], f.own[2], f.own[3], f.kind);
    Classed<char> c;
    Classed<double> d;
    printf("%d %d %d\n", c.built.id, c.left.id, c.after);
    printf("%d %d %.1f\n", d.built.id, d.left.id, d.after);
    {
        Guarded<char> g;
        printf("%d %d %d\n", g.first.id, g.value, g.wide);
    }
    Outer<int> o;
    Outer<double>::Part alone;
    printf("%d %d %.1f\n", o.a.sum(), o.b, alone.sum());
    Derived<int, 6> e;
    printf("%d %d %d\n", e.low, e.own, e.order);
    Table<char> t;
    printf("%d\n", t.kind());
    Pick<int> i;
    Pick<char *> j;
    Pack<int, char, int> k;
    printf("%d %d %d %d\n", i.which, j.which, j.at == 0, k.count);
    return 0;
}
