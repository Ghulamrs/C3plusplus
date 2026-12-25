// [class.base.init]/8 beside a member array of a class nothing builds: a written, a compiler-written and a delegated-to constructor,
// a base, a vptr, two dimensions, `: a()` and the member's own braces.
#include "lifetime.h"
struct Node { int v; Node *under; };
struct Pair { short a; char b; Node n[2]; };

class Stack {
    Node nodes_[8];
    int n_;
public:
    Stack() : n_(0) {}
    explicit Stack(int first) : n_(0) { push(first); }
    void push(int v) { nodes_[n_].v = v; nodes_[n_].under = n_ != 0 ? &nodes_[n_ - 1] : 0; n_++; }
    int second() const { return nodes_[n_ - 1].under->v; }
    int count() const { return n_; }
};

struct Grid {
    Pair cells[2][3];
    int used;
    Grid() : cells(), used(7) {}
    int sum() const {
        int s = 0;
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 3; j++) s += cells[i][j].a + cells[i][j].b + cells[i][j].n[1].v + (cells[i][j].n[0].under == 0 ? 1 : 100);
        return s;
    }
};

struct Row { int at, len; };
struct Table {
    Row rows[3] = {};
    int n;
    Table() : n(3) {}
    explicit Table(int k) : rows{}, n(k) { rows[1].at = k; }
    int sum() const { return rows[0].at + rows[0].len + rows[1].at + rows[1].len + rows[2].at + rows[2].len + n; }
};

struct Shape {
    Row corners[4];
    Shape() { for (int i = 0; i < 4; i++) { corners[i].at = i; corners[i].len = 2 * i; } }
    virtual ~Shape() {}
    virtual int area() const { return corners[3].at * corners[3].len; }
};
struct Named : Shape {
    Row tags[2];
    int id;
    Named(int i) : Shape(), id(i) { tags[0].at = i; tags[1].at = i + 1; }
    int area() const { return tags[0].at + tags[1].at + corners[2].len; }
};

struct Loud {
    int v;
    Loud() : v(1) { lfBuilt(this, "Loud"); }
    Loud(const Loud &o) : v(o.v) { lfBuilt(this, "Loud"); }
    ~Loud() { lfGone(this, "Loud"); }
};
struct Implicit { Loud a; Row rows[2]; Loud b[2]; };          // its constructors and its destructor the compiler's
struct Throws {
    Row rows[2];
    Loud held[3];
    Throws(int k) { rows[0].at = k; if (k > 0) throw k; }
};

int main() {
    lfWatch();
    Stack s;
    s.push(4);
    s.push(9);
    Stack t(5);
    Stack copy(s);
    copy.push(11);
    printf("stack %d %d %d %d\n", s.second(), s.count(), t.count(), copy.second());
    Stack *many = new Stack[2];
    many[1].push(6);
    many[1].push(8);
    printf("new %d %d\n", many[1].second(), many[0].count());
    delete[] many;
    Grid *g = new Grid;
    printf("grid %d %d\n", g->sum(), g->used);
    delete g;
    Table a, b(5);
    printf("table %d %d\n", a.sum(), b.sum());
    Shape shape;
    Named named(6);
    const Shape &as = named;
    printf("area %d %d\n", shape.area(), as.area());
    {
        Implicit one;
        one.rows[1].len = 12;
        Implicit two(one);
        printf("implicit %d %d\n", two.rows[1].len, two.b[1].v);
    }
    try { Throws fine(0); Throws bad(3); printf("not reached %d\n", bad.rows[0].at); } catch (int k) { printf("caught %d\n", k); }
    return 0;
}
