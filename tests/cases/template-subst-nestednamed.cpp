// A class template's nested class and named enumeration, each named by the members around it: a return type, a parameter, a
// typedef, a data member by value and by pointer, a sibling, another nested class's member. The class is made from its read,
// the nested ones declared ahead of the signatures that name them; a nested class the read cannot lay is replayed whole.
extern "C" int printf(const char *, ...);

template <class T> class Row {
public:
    class cursor {
    public:
        cursor(T *p) : p_(p) {}
        T &operator*() const { return *p_; }
        cursor &operator++() { ++p_; return *this; }
        bool operator!=(const cursor &o) const { return p_ != o.p_; }
    private:
        T *p_;
    };
    typedef cursor iterator;
    enum Fill { Empty, Some = 3, Full };
    Row() : n_(0) {}
    Fill push(const T &v) { if (n_ < 4) a_[n_++] = v; return fill(); }
    Fill fill() const { return n_ == 0 ? Empty : n_ == 4 ? Full : Some; }
    bool is(const Fill &f) const { return f == fill(); }
    cursor begin() { return cursor(a_); }
    iterator end() { return iterator(a_ + n_); }
    int from(cursor c) { int n = 0; for (; c != end(); ++c) n++; return n; }
private:
    T a_[4];
    int n_;
};

template <class T> struct Chain {
    struct Node { T v; Node *next; };
    struct Ends { Node *first; Node *last; int n; };
    Ends ends;
    Node spare;
    Chain() { ends.first = ends.last = 0; ends.n = 0; spare.next = 0; }
    Node *add(Node *n) {
        n->next = 0;
        if (ends.last) ends.last->next = n; else ends.first = n;
        ends.last = n;
        ends.n++;
        return n;
    }
    Ends all() const { return ends; }
    T sum() const { T s = T(); for (Node *n = ends.first; n; n = n->next) s = s + n->v; return s; }
};

template <class T, int N> struct Grid {     // a bound the class's read leaves open: replayed whole
    struct Cell { T v[N + 1]; };
    Cell cells[2];
    Cell &at(int i) { return cells[i]; }
};

struct Pair { int a, b; };
Pair operator+(const Pair &x, const Pair &y) { Pair p = { x.a + y.a, x.b + y.b }; return p; }

int main() {
    Row<int> r;
    const int before = r.fill(), after = r.push(5);
    printf("%d %d\n", before, after);
    r.push(6);
    r.push(7);
    int total = 0;
    for (Row<int>::iterator i = r.begin(); i != r.end(); ++i) total += *i;
    const bool full = r.push(8) == Row<int>::Full;
    printf("%d %d %d %d\n", total, r.from(r.begin()), full, r.is(Row<int>::Full));

    Row<short> q;
    Pair one = { 1, 2 };
    q.push(2);
    printf("%d %d\n", *q.begin(), q.from(q.begin()));

    Chain<Pair> c;
    Chain<Pair>::Node x, y;
    x.v = one;
    y.v = one + one;
    c.add(&x);
    const int added = c.add(&y)->v.a;
    printf("%d %d %d\n", added, c.all().n, c.sum().b);

    Chain<double> d;
    d.spare.v = 2.5;
    d.add(&d.spare);
    printf("%.1f %d\n", d.sum(), d.all().first == d.all().last);

    Grid<short, 2> g;
    g.at(1).v[2] = 11;
    printf("%d %d\n", g.at(1).v[2], static_cast<int>(sizeof g));
    return 0;
}
