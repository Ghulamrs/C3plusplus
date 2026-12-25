// `Point p();` declares a function taking nothing and returning a Point. That
// is what C++ reads it as, and a compiler that quietly built an object here
// would compile a program that means something else everywhere else.
#include <cstdio>
class Point {
public:
    Point();
    int x;
};
Point::Point() { x = 1; std::printf("built\n"); }

int main(void) {
    Point p();
    std::printf("nothing built\n");
    return p().x - 7;
}
Point p() { Point made; made.x = 7; return made; }
