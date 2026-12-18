#include <functional>
#include <cstdio>

struct Add {
    int k;
    int operator()(int x) const { return x + k; }
};

int main() {
    std::function<int(int)> g;
    Add a = {5};
    g = a;
    std::function<int(int)> h;
    h = Add{7};
    std::printf("%d %d\n", g(1), h(2));
    return 0;
}
