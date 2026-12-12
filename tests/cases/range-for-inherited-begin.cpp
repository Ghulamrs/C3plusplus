// A range-based for over a class that inherits its begin and end, at a nonzero offset and through a const reference.
#include <stdio.h>

struct Tag { int t = 9; };
struct Row {
    int v[3];
    const int *begin() const { return v; }
    const int *end() const { return v + 3; }
};
struct Named : Row {};
struct Late : Tag, Row {};

int total(const Late &l) {
    int s = 0;
    for (int x : l) s += x;
    return s;
}

int main() {
    Named n;
    n.v[0] = 1; n.v[1] = 2; n.v[2] = 3;
    int s = 0;
    for (int x : n) s += x;
    Late l;
    l.v[0] = 10; l.v[1] = 20; l.v[2] = 30;
    printf("%d %d %d\n", s, total(l), l.t);
    return 0;
}
