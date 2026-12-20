#include <cstdio>
struct Table { static int id(const char *p) { return p != 0 ? 5 : 0; } static int id(int v) { return v + 100; } };
int main() {
    std::printf("%d\n", (Table::id)(3));
    return 0;
}
