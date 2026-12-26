// Default arguments that build an object, call a function, cast or name a string, in a class template's members, a function template and
// member templates: evaluated at each call that leaves them out ([dcl.fct.default]/9), each temporary gone at that call's full expression.
#include <cstdio>
#include <cstring>

int live = 0;
int serial = 0;

struct Guard {
    int v;
    explicit Guard(int n = 6);
    Guard(int a, int b);
    Guard(const Guard &g);
    ~Guard();
};
Guard::Guard(int n) : v(n) { live++; }
Guard::Guard(int a, int b) : v(a * 10 + b) { live++; }
Guard::Guard(const Guard &g) : v(g.v) { live++; }
Guard::~Guard() { live--; }

struct Plain { int a, b; };
struct Text {
    int n;
    Text(const char *s) : n(static_cast<int>(std::strlen(s))) {}
};

int next() { return ++serial; }
int mix(int a, unsigned char b) { return a * 1000 + b; }
const char *word(int n) { return n > 2 ? "long" : "short"; }

template <class T, int N>
class Shelf {
    static int spare(int by) { return N * by; }
    int base_;
public:
    Shelf() : base_(N) {}
    int value(Guard g = Guard(N)) { return g.v * 10 + (live > 0); }
    int reference(const Guard &g = Guard(N, 4)) { return g.v * 10 + live; }
    int plain(Guard g = Guard()) { return g.v; }
    int bytes(Plain p = Plain()) { return p.a + p.b + base_; }
    int parameter(T t = T(), const T &u = T(N)) { return sizeof(t) != 0 && sizeof(u) != 0 ? base_ : 0; }
    int called(int a = next(), int b = spare(N + 1)) { return a * 1000 + b; }
    int nested(int a = mix(spare(2), static_cast<unsigned char>(256 + N)), int b = -next()) { return a + b; }
    int cast(unsigned a = static_cast<unsigned>(-1), int b = int(2.75) + (int)3.5, short c = static_cast<short>(65536 + N)) { return (a == ~0u ? 100 : 0) + b * 10 + c; }
    int string(const char *s = "shelf", const char *t = word(N)) { return static_cast<int>(std::strlen(s) * 10 + std::strlen(t)); }
    int converted(Text t = "four", const Text &u = "sixsix") { return t.n * 10 + u.n; }
    template <class U> int own(U u, int b = N + 5, Guard g = Guard(N)) { return static_cast<int>(u) * 1000 + b * 10 + g.v; }
};

template <class T> int held(T t, Guard h = Guard(sizeof(T)), const Guard &r = Guard(2, 1)) { return static_cast<int>(t) * 1000 + h.v * 100 + r.v; }
template <class T> int made(int n, T t = T(3), const T &u = T()) { return n + (sizeof(t) == sizeof(u) ? t.v * 10 + u.v : 0); }
template <class T> int spelled(T t, const char *s = "abc", Text x = "de") { return static_cast<int>(t) + static_cast<int>(std::strlen(s)) * 10 + x.n; }

struct Host {
    static int half(int n) { return n / 2; }
    template <class T> int own(T t, int n = half(14), Guard g = Guard(1, 2), const char *s = "host") {
        return static_cast<int>(t) * 1000 + n * 100 + g.v + static_cast<int>(std::strlen(s));
    }
};

template <class T, int N> void all() {
    Shelf<T, N> s;
    std::printf("%d\n", s.value());
    std::printf("%d\n", s.value(Guard(1)));
    std::printf("%d\n", s.reference());
    std::printf("%d %d %d\n", s.plain(), s.bytes(), s.parameter());
    std::printf("%d\n", s.called());
    std::printf("%d\n", s.called());
    std::printf("%d\n", s.nested());
    std::printf("%d %d %d\n", s.cast(), s.string(), s.converted());
    std::printf("%d\n", s.own(T(1)));
    std::printf("live %d\n", live);
}

int main() {
    all<int, 3>();
    all<char, 2>();
    Shelf<Guard, 5> g;
    std::printf("%d\n", g.parameter());
    std::printf("%d\n", held(1));
    std::printf("%d\n", held(short(2), Guard(7)));
    std::printf("%d\n", made<Guard>(1));
    std::printf("%d %d\n", spelled(4), spelled(4, "z"));
    Host h;
    std::printf("%d %d\n", h.own(2), h.own('\1', 3));
    std::printf("live %d\n", live);
    return 0;
}
