#include <cstdio>
#include <string>
#include <utility>
int main() {
    std::pair<std::string, int> in(std::string("b"), 2);
    std::pair<std::pair<std::string, int>, std::string> nest(in, "n");
    std::pair<std::pair<std::string, long>, std::string> nest2(nest);
    std::printf("%s %ld\n", nest2.first.first.c_str(), nest2.first.second);
    return 0;
}
