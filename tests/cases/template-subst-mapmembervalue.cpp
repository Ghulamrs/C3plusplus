#include <map>
#include <unordered_map>
#include <string>
#include <cstdio>
struct Entry { std::string name; int count; };
int main() {
    std::map<int, Entry> m;
    m[3].name = "three";
    m[3].count += 2;
    std::unordered_map<int, Entry> u;
    u[7].count++;
    printf("%s %d %d %d %d\n", m[3].name.c_str(), m[3].count, m[4].count, (int)m[4].name.size(), u[7].count);
    return 0;
}
