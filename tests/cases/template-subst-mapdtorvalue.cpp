#include <cstdio>
#include <map>
#include <string>

struct Own {
    int v;
    Own() : v(0) {}
    ~Own() { std::printf("~%d ", v); }
};

int main() {
    std::map<int, Own> m;
    m[1].v = 5;
    m[2].v = 6;
    std::printf("%d %d\n", m[1].v, int(m.size()));
}
