// R5-c: `return p()[i];` and `return *p();` as include/string writes them - an element or *p of a call returning a pointer to a
// scalar is no class's object, so its reference return copies nothing; beside it a pointer to a class, which stays the replay's.
#include <stdio.h>

struct Cell { int v; };

template <class C> struct Buf {
    C d_[4];
    C *p() { return d_; }
    const C *p() const { return d_; }
    C &at(int i) { return p()[i]; }
    const C &first() const { return *p(); }
    C &back() { return p()[3]; }
    void clear() { p()[0] = C(); }
};

int main() {
    Buf<char> b;
    b.d_[0] = 'a'; b.d_[1] = 'b'; b.d_[2] = 'c'; b.d_[3] = 'd';
    b.at(2) = 'x';
    printf("%c %c %c\n", b.at(1), b.first(), b.back());
    b.clear();
    printf("%d %c\n", b.first(), b.at(2));
    Buf<int> n;
    for (int i = 0; i < 4; i++) n.d_[i] = 10 * i;
    n.back() += 5;
    printf("%d %d %d\n", n.first(), n.at(2), n.back());
    Buf<Cell> c;
    for (int i = 0; i < 4; i++) c.d_[i].v = i + 1;
    printf("%d %d\n", c.first().v, c.at(3).v);
    return 0;
}
