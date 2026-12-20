#include <cstdio>
static int dtors;
struct WithDtor { int x; ~WithDtor() { dtors++; } };
struct H {
    WithDtor w;
    H(WithDtor &&b) : w(static_cast<WithDtor &&>(b)) {}
};
int main() {
    {
        H h((WithDtor()));
        std::printf("%d\n", h.w.x * 0);
    }
    std::printf("d%d\n", dtors);
    return 0;
}
