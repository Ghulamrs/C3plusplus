// R5 (m8r5k45): `*b = std::move(held)`, `held` an `auto` local and It a pointer to a class the binding does not hold
// (std::__sort_swap's shape) - the made body assigns through `*p` by the class's operator= or its bytes.
// std::move written here, as [utility]'s: the box's clang reads MSVC's <utility>, which is not C++11.
#include "lifetime.h"

namespace std {
template <class T> struct remove_reference { typedef T type; };
template <class T> struct remove_reference<T &> { typedef T type; };
template <class T> typename remove_reference<T>::type &&move(T &&t) { return static_cast<typename remove_reference<T>::type &&>(t); }
}

struct Pt {
    int x, y;
};

struct Tag {
    int v;
    Tag(int a);
    Tag(const Tag &o);
    Tag &operator=(const Tag &o);
    ~Tag();
};
Tag::Tag(int a) : v(a) { lfBuilt(this, "Tag"); }
Tag::Tag(const Tag &o) : v(o.v) { lfBuilt(this, "Tag"); }
Tag &Tag::operator=(const Tag &o) { v = o.v + 100; return *this; }
Tag::~Tag() { lfGone(this, "Tag"); }

template <class It>
void swapAt(It a, It b) {
    auto held = std::move(*a);
    *a = std::move(*b);
    *b = std::move(held);
}

int main() {
    lfWatch();
    Pt p[2] = { { 1, 2 }, { 3, 4 } };
    swapAt(p, p + 1);
    printf("%d %d %d %d\n", p[0].x, p[0].y, p[1].x, p[1].y);
    {
        Tag t[2] = { Tag(5), Tag(7) };
        swapAt(t, t + 1);
        printf("%d %d\n", t[0].v, t[1].v);
    }
    return 0;
}
