// [stmt.ambig]/1: `Log(k + 1);` cannot be a declaration - no declarator is `k + 1` - so it is a cast, and so are `Log(make(8));`,
// `Log(7);` and `Log(k) << 2;`. What can be a declarator still declares: `T(x);`, `T(*p) = &x;`, `T(*f)(int) = h;`.
#include <cstdio>

struct Log {
    int v;
    Log(int x) : v(x) { std::printf("log %d\n", x); }
    ~Log() { std::printf("end %d\n", v); }
    Log &operator<<(int more) { std::printf("more %d\n", more); return *this; }
};
struct Point {
    int x, y;
};
static int made = 0;
static Point make(int v) { Point p = { v, v }; made++; return p; }
static int next(int v) { return v + 1; }

template <class T>
void run(int k) {
    T(k + 1);
    T(k * 2);
    T(next(k));
    T((k + 5));
    std::printf("run\n");
}

typedef int Int;

int main() {
    int k = 4;
    Log(k + 1);
    Log(8);
    Log(-k);
    Log(k) << 2;
    Log(Int(k));
    Point(make(8));
    std::printf("made %d\n", made);
    run<Log>(3);
    Int(x);
    x = 3;
    Int(*p) = &x;
    Int(&r) = x;
    Int(*f)(int) = next;
    Int(a[2]);
    a[0] = 1;
    a[1] = 2;
    Int(u) = 4, w = 5;
    std::printf("%d %d %d %d %d %d\n", *p, r, f(1), a[0] + a[1], u, w);
    return 0;
}
