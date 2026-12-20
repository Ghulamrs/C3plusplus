#include <cstdio>

struct Raw {
    int a;
    int b;
};

struct Cooked {
    int sum;
};

struct Cook {
    int bias;
    template <class R> void cook(const R &r, Cooked &out) const;
    int run(const Raw &r) const;
};

int Cook::run(const Raw &r) const {
    Cooked c;
    cook(r, c);
    return c.sum;
}

template <class R> void Cook::cook(const R &r, Cooked &out) const { out.sum = r.a + r.b + bias; }

int main() {
    Cook k;
    k.bias = 4;
    Raw r;
    r.a = 2;
    r.b = 5;
    std::printf("%d\n", k.run(r));
    return 0;
}
