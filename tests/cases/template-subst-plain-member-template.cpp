#include <cstdio>

struct Add {
    int *total;
    void operator()(int v) const { *total += v; }
};
struct Scale {
    int *total;
    int by;
    void operator()(int v) const { *total += by * v; }
};

struct Walker {
    int xs[3];
    int total;
    template <class Visit> void each(Visit visit) const {
        for (int k = 0; k < 3; k++) visit(xs[k]);
    }
    template <class T> int plus(T x) const { return total + static_cast<int>(x); }
    void run() {
        Add a = {&total};
        each(a);
        Scale s = {&total, 10};
        each(s);
    }
};

int main() {
    Walker w = {{1, 2, 3}, 0};
    w.run();
    std::printf("%d %d %d\n", w.total, w.plus(4L), w.plus('a'));
    return 0;
}
