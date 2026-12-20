#include <cstdio>
struct Node { int v; Node *next; };
template <class T, int N> struct Blocks {
    T a_[N][4];
    Blocks() {}
};
int main() {
    Blocks<Node, 3> n; n.a_[1][2].v = 70;
    std::printf("%d\n", n.a_[1][2].v);
    return 0;
}
