#include <cstdio>
#include <new>
int main() {
    int *p = static_cast<int *>(operator new(sizeof(int)));
    *p = 5;
    std::printf("%d\n", *p);
    operator delete(p);
    return 0;
}
