// Two blocks of one function each define a class of the same name: two classes, each with its own constructor,
// destructor, members and vtable, and a third block's again - as two overloads of one name already were.
#include <stdio.h>

struct Shape { virtual ~Shape() {} virtual int sides() const = 0; };

static int count(const Shape &s) { return s.sides(); }

int build(int k) {
    if (k == 0) {
        struct Piece { int v; Piece(int x) : v(x) { printf("make%d ", v); } ~Piece() { printf("end%d ", v); } } p(1);
        return p.v;
    }
    if (k == 1) {
        struct Piece : Shape { int sides() const { return 3; } } t;
        return count(t);
    }
    struct Piece : Shape { int n = 4; int sides() const { return n; } int twice() const { return n * 2; } } q;
    return count(q) * 10 + q.twice();
}

int main() {
    const int a = build(0), b = build(1), c = build(2);
    printf("| %d %d %d\n", a, b, c);
    return 0;
}
