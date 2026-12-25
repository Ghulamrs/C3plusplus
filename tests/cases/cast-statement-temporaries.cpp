// `T(a);` as a statement of a template, T a class: a temporary built and destroyed at the end of its full expression
// ([class.temporary]/3) - one value, two, none, under a cast to void, two in a comma, and one whose constructor throws between.
#include "lifetime.h"

static int budget = 1000;
struct Boom {};
struct Log {
    int v;
    Log();
    Log(int x);
    Log(int x, int y);
    ~Log();
};
Log::Log() : v(0) { lfBuilt(this, "Log"); printf("none\n"); }
Log::Log(int x) : v(x) {
    if (--budget == 0) throw Boom();
    lfBuilt(this, "Log");
    printf("one %d\n", x);
}
Log::Log(int x, int y) : v(x * y) { lfBuilt(this, "Log"); printf("two %d %d\n", x, y); }
Log::~Log() { lfGone(this, "Log"); printf("end %d\n", v); }
struct Plain { int x; Plain(int k) : x(k) { printf("plain %d\n", k); } Plain(int a, int b) : x(a + b) { printf("plain %d %d\n", a, b); } };

template <class T> void one(int k) {
    T(k + 1);
    T((k + 2));
    T(8);
    printf("one done\n");
}
template <class T> void two(int a, int b) {
    T(a, b);
    T(a + 1, b * 2);
    printf("two done\n");
}
template <class T> void none() {
    T();
    (void)T();
    T(), T();
    printf("none done\n");
}
template <class T> void discarded(int a, int b) {
    (void)T(a + 0);
    static_cast<void>(T(b));
    (void)T(a, b);
    T(a + 0), T(b + 0);
    T(a, b), T(a + 1), (void)T(b, a);
    printf("discarded done\n");
}
template <class T> void broken(int a, int b) {
    T first(a);
    T(a + 1), T(b + 1), T(a + b);
    printf("not reached\n");
}
template <class T> struct Maker {
    int n;
    explicit Maker(int k) : n(k) {}
    void run() const { T(n + 1); T(n, n); }
};

int main() {
    lfWatch();
    one<Log>(3);
    two<Log>(2, 5);
    none<Log>();
    discarded<Log>(4, 6);
    for (int at = 1; at <= 4; at++) {
        budget = at;
        try { broken<Log>(1, 2); } catch (const Boom &) { printf("caught %d\n", at); }
        budget = 1000;
    }
    Maker<Log>(7).run();
    one<Plain>(3);
    two<Plain>(2, 5);
    discarded<Plain>(4, 6);
    one<int>(3);
    return 0;
}
