#include <cstdio>
template <class It> void bump(It at) { *++at += 5; *at++ *= 2; }
int main() {
    int e[] = { 1, 2, 3 };
    bump(e);
    std::printf("%d %d %d\n", e[0], e[1], e[2]);
    return 0;
}
