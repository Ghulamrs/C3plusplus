#include <cstdio>

struct ByValue {
    int tag;
    ByValue() : tag(0) {}
    ByValue &operator=(ByValue o) { tag = o.tag; return *this; }
};
ByValue valueOf(int i) { ByValue c; c.tag = i; return c; }

int main() {
    ByValue d;
    d = valueOf(3);
    std::printf("%d\n", d.tag);
    return 0;
}
