#include <cstdio>

struct Own {
    int v;
    Own() : v(7) { std::printf("make "); }
    ~Own() { std::printf("~%d ", v); }
};

struct Plain {
    int v;
};

template <class T> struct Box {
    int k;
    T t;
    explicit Box(int a) : k(a), t() {}
};

int main() {
    {
        Box<Own> b(3);
        std::printf("%d %d | ", b.k, b.t.v);
        Box<Plain> p(4);
        std::printf("%d %d\n", p.k, p.t.v);
    }
    std::printf("\n");
}
