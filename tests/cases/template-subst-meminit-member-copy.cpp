#include <cstdio>
#include <string>
#include <utility>

int main() {
    std::pair<const std::string, int> k(std::string("key"), 4);
    std::pair<std::string, int> p(k);
    std::pair<const char *, std::string> c("wide", std::string("pair"));
    std::pair<std::string, std::string> w(c);
    std::printf("%s %d %s %s\n", p.first.c_str(), p.second, w.first.c_str(), w.second.c_str());
    return 0;
}
