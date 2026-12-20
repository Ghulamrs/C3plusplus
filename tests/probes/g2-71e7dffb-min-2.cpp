#include <cstdio>
#include <string>
int main() {
    std::string s("a");
    std::printf("%d %d\n", s < "b", "b" < s);
    return 0;
}
