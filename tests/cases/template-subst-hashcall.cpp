#include <cstdio>
#include <string>

int main() {
    const std::string a("tree"), b("tree"), c("tres");
    std::hash<std::string> h;
    std::printf("%d %d\n", h(a) == h(b), h(a) != h(c));
}
