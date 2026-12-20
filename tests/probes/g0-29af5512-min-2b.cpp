#include <cstdio>
#include <functional>
struct V { int v; virtual int get() const { return v; } };
int vo(V v) { return v.get(); }
int main() {
    V v; v.v = 9;
    std::function<int(V)> fv = vo;
    printf("%d\n", fv(v));
    return 0;
}
