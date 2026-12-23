// [temp.names]/3: a `>` inside parentheses in a template argument list is the operator, so a member template returning
// `V<(N > K ? 1 : 2)>` is a member function template and no constructor's; outside them a `>>` closes two lists.
extern "C" int printf(const char *, ...);

template <int N> struct V { int v; int size() const { return N * 100 + v; } };
template <class T> struct Wrap { T t; };

template <int N> struct Pick {
    int base;
    template <int K> V<(N > K ? 1 : 2)> than() const { V<(N > K ? 1 : 2)> r; r.v = base + K; return r; }
    template <int K> V<(N >> K)> shifted() const { V<(N >> K)> r; r.v = base - K; return r; }
    template <class U> Wrap<Wrap<U>> nested(U) const { return Wrap<Wrap<U>>(); }
    template <int K> static V<(K > 2)> flag(int by) { V<(K > 2)> r; r.v = by; return r; }
};

struct Plain {
    template <int K> V<(K > 4 ? K : 4)> least() const { V<(K > 4 ? K : 4)> r; r.v = 1; return r; }
};

int main() {
    Pick<5> p = { 10 };
    printf("%d %d\n", p.than<3>().size(), p.than<7>().size());
    printf("%d %d\n", p.shifted<1>().size(), p.shifted<2>().size());
    printf("%d %.1f\n", p.nested(4).t.t, p.nested(0.5).t.t);
    printf("%d %d\n", Pick<5>::flag<3>(7).size(), Pick<5>::flag<1>(8).size());
    printf("%d %d\n", Plain().least<9>().size(), Plain().least<2>().size());
    return 0;
}
