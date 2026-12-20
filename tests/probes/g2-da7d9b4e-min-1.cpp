#include <cstdio>
#include <utility>
static int dtors;
struct WithDtor { int x; ~WithDtor() { dtors++; } };
int main() {
    {
        std::pair<const int, WithDtor> u(2, WithDtor());
        std::printf("%d\n", u.first);
    }
    std::printf("d%d\n", dtors);
    return 0;
}
