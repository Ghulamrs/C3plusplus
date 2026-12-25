// A constructor chosen while the choice itself declares functions: To's template constructor is instantiated for each From<N>, so the
// table of functions grows at one of these 300 conversions, with an earlier candidate's record in hand.
#include <cstdio>

template <int N> struct From { int v; };
struct To {
    int v;
    To(const int *p) : v(*p) {}
    template <int N> To(const From<N> &f) : v(f.v + N) {}
    template <int N> To(From<N> &&f) : v(f.v + 2 * N) {}
};
static int take(To a, const char *) { return a.v; }
template <int N> static From<N> make() { From<N> f = { 1 }; return f; }

int main() {
    int sum = 0;
#define ONE(n) sum += take(make<n>(), "");
#define TEN(n) ONE(n##0) ONE(n##1) ONE(n##2) ONE(n##3) ONE(n##4) ONE(n##5) ONE(n##6) ONE(n##7) ONE(n##8) ONE(n##9)
#define HUNDRED(n) TEN(n##0) TEN(n##1) TEN(n##2) TEN(n##3) TEN(n##4) TEN(n##5) TEN(n##6) TEN(n##7) TEN(n##8) TEN(n##9)
    HUNDRED(1) HUNDRED(2) HUNDRED(3)
    std::printf("%d\n", sum);
    return 0;
}
