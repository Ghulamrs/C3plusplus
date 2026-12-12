// A member template names its namespace's types unqualified, in its return type and its body, though the call
// that instantiates it stands outside that namespace: a class's, a class template's, an enumeration and a typedef.
#include <stdio.h>

namespace shapes {
enum class Kind { square, round };
struct Size { int w, h; };
typedef long Area;

struct Maker {
    template <class T> Size make(T side) const { Size s = { side, side * 2 }; return s; }
    template <class T> Kind kind(T corners) const { return corners ? Kind::square : Kind::round; }
};

template <class U> struct Box {
    U scale;
    template <class T> Area area(T side) const { Area a = side * side; return a * scale; }
};
}

int main() {
    shapes::Maker m;
    const shapes::Size s = m.make(3);
    shapes::Box<int> b = { 2 };
    printf("%d %d %d %d %ld\n", s.w, s.h, m.kind(4) == shapes::Kind::square, m.kind(0) == shapes::Kind::round, b.area(5));
    return 0;
}
