#include <cstdio>
struct Table { static int stat(int v) { return v + 1; } };
struct Sub : Table {
    static int noThis(int a) { return Sub::stat(a) * 100; }
};
int main() {
    std::printf("%d %d\n", Sub::noThis(3), Sub::stat(4));
    return 0;
}
