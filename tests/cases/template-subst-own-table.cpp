// M8.6: a class template whose table is not its first base's alone, made from its read: a table of its own over plain bases,
// new virtuals after a polymorphic base's, a pure one over a base's function, a written virtual destructor over a base's.
#include "lifetime.h"

struct Link { Link *next; char tag; };
struct Empty {};
struct Shape {
    int id;
    explicit Shape(int i);
    virtual ~Shape();
    virtual int area() const;
    virtual int sides() const = 0;
};
Shape::Shape(int i) : id(i) { lfBuilt(this, "Shape"); }
Shape::~Shape() { lfGone(this, "Shape"); }
int Shape::area() const { return 0; }

template <class T> struct Node : Link, Empty {     // its vptr in front of both bases
    T value;
    explicit Node(T v) : value(v) { next = 0; tag = 'n'; lfBuilt(static_cast<const Node *>(this), "Node"); }
    virtual ~Node() { lfGone(static_cast<const Node *>(this), "Node"); }
    virtual int weigh(int by) const { return static_cast<int>(value) * by; }
    virtual int weigh(char by) const { return static_cast<int>(value) + by; }
};
template <class T> struct Quad : Shape {           // sides fills a slot, width and widen take new ones
    T w;
    explicit Quad(T x) : Shape(4), w(x) { lfBuilt(&w, "Quad"); }
    ~Quad() { lfGone(&w, "Quad"); }
    int sides() const { return 4; }
    virtual T width() const { return w; }
    virtual void widen(T by) { w = w + by; }
};
template <class T> struct Open : Shape {           // area pure again
    T k;
    Open() : Shape(9), k(3) {}
    int area() const = 0;
    int sides() const { return static_cast<int>(sizeof(T)) + k; }
};
struct Wide : Quad<int> {
    Wide();
    int area() const;
    int width() const;
};
Wide::Wide() : Quad<int>(6) {}
int Wide::area() const { return w * w; }
int Wide::width() const { return 100 + w; }
struct Shut : Open<char> { int area() const; };
int Shut::area() const { return 77; }
struct Heavy : Node<short> {
    Heavy();
    int weigh(int by) const;
};
Heavy::Heavy() : Node<short>(5) {}
int Heavy::weigh(int by) const { return 1000 + value * by; }

int areaOf(const Shape &s) { return s.area() * 10 + s.sides(); }
int widthOf(const Quad<int> &q) { return q.width(); }
int weighed(const Node<int> &n) { return n.weigh(3) * 1000 + n.weigh('\2'); }
int weighed(const Node<double> &n) { return n.weigh(3) * 1000 + n.weigh('\2'); }
int weighed(const Node<short> &n) { return n.weigh(3) * 1000 + n.weigh('\2'); }

int main() {
    lfWatch();
    {
        Node<int> n(7);
        Node<double> d(2.5);
        Heavy h;
        Link *l = &d;
        n.next = l;
        printf("%d %d %d %c\n", weighed(n), weighed(d), weighed(h), n.next->tag);
        Quad<int> q(5);
        q.widen(3);
        Quad<char> c(2);
        Wide w;
        w.widen(1);
        printf("%d %d %d %d %d %d\n", areaOf(q), areaOf(c), areaOf(w), widthOf(q), widthOf(w), c.width());
        Shut s;
        printf("%d %d\n", areaOf(s), s.id);
        Shape *p = new Wide;
        delete p;
        Node<short> *k = new Heavy;
        delete k;
    }
    return 0;
}
