// `delete[] p` over a parameter bound to a class with a destructor - the cookie's count and the class's loop, a null pointer,
// a virtual destructor, an over-aligned element, a const pointee - and `new T[n]` of a class nothing builds, beside an int.
#include "lifetime.h"

struct Point { int x, y; };
struct Segment { Point from, to; const char *name; };
struct Loud {
    int v;
    Loud() : v(3) { lfBuilt(this, "Loud"); }
    ~Loud() { lfGone(this, "Loud"); }
};
struct Base {
    int id;
    Base() : id(8) { lfBuilt(this, "Base"); }
    virtual ~Base() { lfGone(this, "Base"); }
};
struct Wide {
    alignas(16) int v;
    Wide() : v(5) { lfBuilt(this, "Wide"); }
    ~Wide() { lfGone(this, "Wide"); }
};

template <class T> class Owner {                        // takes an array and ends it
    T *held_;
    int n_;
    Owner(const Owner &);
    Owner &operator=(const Owner &);
public:
    Owner(T *p, int n) : held_(p), n_(n) {}
    ~Owner() { delete[] held_; }
    void reset(T *p, int n) { delete[] held_; held_ = p; n_ = n; }
    void clear() { if (held_) { delete[] held_; held_ = 0; } n_ = 0; }
    int size() const { return n_; }
    T &operator[](int i) { return held_[i]; }
};

template <class T> T *blank(int n) { return new T[n]; }
template <class T> void drop(T *p) { delete[] p; }

template <class T> class Heap {                         // both ends of the array in one class
    T *slots_;
    int cap_, n_;
    Heap(const Heap &);
    Heap &operator=(const Heap &);
public:
    explicit Heap(int cap) : slots_(new T[cap]), cap_(cap), n_(0) {}
    ~Heap() { delete[] slots_; }
    void push(const T &v) { if (n_ < cap_) { slots_[n_] = v; n_++; } }
    const T &top() const { return slots_[n_ - 1]; }
    int count() const { return n_; }
};

int main() {
    lfWatch();
    {
        Owner<Loud> a(new Loud[3], 3);
        printf("owner %d %d\n", a.size(), a[2].v);
        a.reset(new Loud[2], 2);
        a.clear();
        a.reset(new Loud[1], 1);
        Owner<Loud> none(0, 0);
        Owner<Base> b(new Base[2], 2);
        printf("base %d\n", b[1].id);
        Owner<Wide> w(new Wide[4], 4);
        printf("wide %d %d\n", w[3].v, (int)(reinterpret_cast<unsigned long long>(&w[0]) % 16));
        Owner<int> i(new int[2], 2);
        i[1] = 6;
        Owner<Point> p(new Point[2], 2);
        p[1].y = 4;
        printf("plain %d %d\n", i[1], p[1].y);
    }
    drop<const Loud>(new Loud[2]);
    drop<Loud>(0);
    Point *pts = blank<Point>(5);
    for (int i = 0; i < 5; i++) { pts[i].x = i; pts[i].y = i * i; }
    printf("blank %d %d\n", pts[4].x, pts[4].y);
    drop(pts);
    Heap<Segment> h(4);
    Segment s = { { 1, 2 }, { 3, 4 }, "side" };
    h.push(s);
    s.name = "edge";
    s.to.y = 9;
    h.push(s);
    printf("heap %d %s %d\n", h.count(), h.top().name, h.top().to.y);
    Heap<double> d(2);
    d.push(1.5);
    printf("heap %d %.1f\n", d.count(), d.top());
    return 0;
}
