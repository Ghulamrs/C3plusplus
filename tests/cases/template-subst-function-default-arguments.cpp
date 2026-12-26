// A function template called without its last arguments, [temp.inst]/12: each default is read in the template's scope and
// evaluated under the call's own arguments, at each call that leaves it out.
#include <cstdio>

namespace lib {
enum Level { low = 1, high = 9 };
const int width = 12;
int made = 0;
int fresh() { return ++made; }

struct Held {
    int v;
    Held(int n);
    Held(const Held &h);
    ~Held();
};
int live = 0;
Held::Held(int n) : v(n) { live++; }
Held::Held(const Held &h) : v(h.v) { live++; }
Held::~Held() { live--; }

template <class T> int plain(T t, int b = 7, char c = 'c', bool d = false) { return static_cast<int>(t) + b + c + d; }
template <class T> int level(T t, Level l = high, int w = width) { return static_cast<int>(t) + l * 100 + w; }
template <class T> int zero(int n, T t = T(), T u = T(2)) { return n * 100 + static_cast<int>(t) * 10 + static_cast<int>(u); }
template <int N, class T> int scaled(T t, int b = N * 3 - 1, int s = sizeof(T) + N) { return static_cast<int>(t) * 1000 + b * 10 + s; }
template <class T> int bound(T t, const int &n = 15, const T &z = T()) { return static_cast<int>(t) + n + static_cast<int>(z); }
template <class T> int pointed(T t, const T *p = nullptr) { return p == nullptr ? static_cast<int>(t) : 0; }
template <class T> int called(T t, int n = fresh()) { return static_cast<int>(t) * 100 + n; }
template <class T> int held(T t, Held h = Held(sizeof(T))) { return static_cast<int>(t) * 100 + h.v * 10 + (live > 0); }
template <class T, class... Rest> int packed(T t, Rest... rest);
template <class T, class... Rest> int packed(T t, Rest...) { return static_cast<int>(t) + static_cast<int>(sizeof...(Rest)); }
template <class... Ts> int counted(int n = sizeof...(Ts)) { return n; }
}

struct Host {
    template <class T> int own(T t, int n = lib::width + 1) { return static_cast<int>(t) + n; }
};

// A default that does not fit T is an error only where a call uses it.
struct Bare { explicit Bare(int n); int v; };
Bare::Bare(int n) : v(n) {}
template <class T> int unused(int n, T t = T()) { return n + t.v; }

template <class T> void all() {
    std::printf("%d %d\n", lib::plain(T(1)), lib::plain(T(1), 2));
    std::printf("%d %d\n", lib::level(T(1)), lib::level(T(1), lib::low));
    std::printf("%d %d\n", lib::zero<T>(1), lib::zero(1, T(4)));
    std::printf("%d %d\n", lib::scaled<3>(T(1)), lib::scaled<-2>(T(1), 5));
    std::printf("%d %d\n", lib::bound(T(1)), lib::pointed(T(6)));
    std::printf("%d\n", lib::called(T(1)));
    std::printf("%d\n", lib::called(T(1)));
    std::printf("%d\n", lib::held(T(1)));
    std::printf("live %d\n", lib::live);
}

int main() {
    all<int>();
    all<short>();
    all<char>();
    std::printf("%d %d\n", lib::zero<double>(1), lib::bound(2.0));
    std::printf("%d %d\n", lib::packed(1), lib::packed(1, 2, 3));
    std::printf("%d %d\n", lib::counted<int, char>(), lib::counted<>());
    Host h;
    std::printf("%d\n", h.own(2));
    std::printf("%d\n", unused(1, Bare(4)));
    return 0;
}
