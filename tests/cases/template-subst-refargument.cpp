#include <cstdio>
#include <string>

int main() {
    const std::string a("abc"), b("abd");
    std::printf("%d %d %d %d\n", a < b, a > b, a <= a, b >= a);
}
