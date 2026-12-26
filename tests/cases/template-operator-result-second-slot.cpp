// An operator's result of a class with a destructor, assigned by the class's operator= in a template: to a local, through a
// reference, from an element, in a loop, through a pointer, twice in one body - and a class with no destructor beside it.
#include "lifetime.h"

class Counted {
    int v_;

public:
    Counted();
    Counted(int v);
    Counted(const Counted &o);
    ~Counted();
    Counted &operator=(const Counted &o);
    Counted operator+(const Counted &o) const;
    int value() const;
};
Counted::Counted() : v_(0) { lfBuilt(this, "Counted"); }
Counted::Counted(int v) : v_(v) { lfBuilt(this, "Counted"); }
Counted::Counted(const Counted &o) : v_(o.v_) { lfBuilt(this, "Counted"); }
Counted::~Counted() { lfGone(this, "Counted"); }
Counted &Counted::operator=(const Counted &o) {
    v_ = o.v_;
    return *this;
}
Counted Counted::operator+(const Counted &o) const { return Counted(v_ + o.v_); }
int Counted::value() const { return v_; }

struct Plain {
    int v_;
    Plain();
    Plain(int v);
    Plain &operator=(const Plain &o);
    Plain operator+(const Plain &o) const;
    int value() const;
};
Plain::Plain() : v_(0) {}
Plain::Plain(int v) : v_(v) {}
Plain &Plain::operator=(const Plain &o) {
    v_ = o.v_;
    return *this;
}
Plain Plain::operator+(const Plain &o) const { return Plain(v_ + o.v_); }
int Plain::value() const { return v_; }

template <class T> int local(const T &a, const T &b) {
    T c;
    c = a + b;
    return c.value();
}
template <class T> void reference(T &into, const T &a) { into = into + a; }
template <class T> void element(T &into, const T *v, int i) { into = into + v[i]; }
template <class T> void looped(T &into, const T *v, int n) {
    for (int i = 0; i < n; ++i)
        into = into + v[i];
}
template <class T> void pointer(T *p, const T &a, const T &b) { *p = a + b; }
template <class T> void twice(T &into, const T &a) {
    into = into + a;
    into = a + into;
}

template <class T> void all(const char *name) {
    T v[3];
    v[0] = T(1);
    v[1] = T(2);
    v[2] = T(4);
    T sum(10);
    printf("%s local %d\n", name, local(v[0], v[1]));
    reference(sum, v[2]);
    printf("%s reference %d\n", name, sum.value());
    element(sum, v, 1);
    printf("%s element %d\n", name, sum.value());
    looped(sum, v, 3);
    printf("%s looped %d\n", name, sum.value());
    pointer(&sum, v[1], v[2]);
    printf("%s pointer %d\n", name, sum.value());
    twice(sum, v[0]);
    printf("%s twice %d\n", name, sum.value());
}

int main() {
    lfWatch();
    all<Counted>("Counted");
    all<Plain>("Plain");
    return 0;
}
