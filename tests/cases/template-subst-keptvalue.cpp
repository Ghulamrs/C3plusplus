#include <cstdio>
#include <string>

static int sign(int v) { return v < 0 ? -1 : v > 0; }

int main() {
    const std::string s("hello world");
    std::printf("%d %d %d\n", sign(s.compare(6, 5, "world")), sign(s.compare(0, 4, "hello")), sign(s.compare(0, 5, "help!")));
}
