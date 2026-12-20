#include <cstdio>
template <class T> int f(const T &want) { return (int)sizeof(T); }
int main() {
    char buf[3] = "zz";
    int a = f("zz");
    int b = f(buf);
    std::printf("%d %d\n", a, b);
    return 0;
}
