// Member bodies over a bool or an enumeration non-type parameter, each bound twice (cx-m86r).
#include <stdio.h>

enum Mode { Slow = 1, Fast = 4, Wild = 9 };
enum class Tone : int { Low = -3, High = 7 };

template <bool B> struct Flag {
    int pick(int a, int b) const;
    int twice() const;
};
template <bool B> int Flag<B>::pick(int a, int b) const { return B ? a : b; }
template <bool B> int Flag<B>::twice() const { int r = B; return r + B * 10; }

template <Mode M, int N> struct Speed {
    int scaled(int x) const;
    bool fast() const;
};
template <Mode M, int N> int Speed<M, N>::scaled(int x) const { return x * M + N; }
template <Mode M, int N> bool Speed<M, N>::fast() const { return M == Fast; }

template <Tone T> struct Voice {
    int level() const;
    bool high() const;
};
template <Tone T> int Voice<T>::level() const { return static_cast<int>(T) * 2; }
template <Tone T> bool Voice<T>::high() const { return T == Tone::High; }

struct Plain {
    template <int K> int times(int x) const { return x * K; }
    template <bool B> int either(int a, int b) const { return B ? a : b; }
};

template <int N> struct Grid {
    template <int K> int cell(int x) const;
    template <Mode M> int moded(int x) const { return x * N + M; }
};
template <int N> template <int K> int Grid<N>::cell(int x) const { return x * N + K; }

int main() {
    Plain p;
    printf("%d %d %d %d\n", p.times<3>(4), p.times<-2>(5), p.either<true>(1, 2), p.either<false>(1, 2));
    Grid<10> g;
    Grid<-1> h;
    printf("%d %d %d %d\n", g.cell<3>(2), h.cell<3>(2), g.moded<Fast>(1), h.moded<Wild>(1));
    Flag<true> t;
    Flag<false> f;
    printf("%d %d %d %d\n", t.pick(1, 2), f.pick(1, 2), t.twice(), f.twice());
    Speed<Slow, 2> s;
    Speed<Wild, -1> w;
    printf("%d %d %d %d\n", s.scaled(3), w.scaled(3), s.fast() ? 1 : 0, w.fast() ? 1 : 0);
    Speed<Fast, 0> q;
    printf("%d %d\n", q.scaled(5), q.fast() ? 1 : 0);
    Voice<Tone::Low> lo;
    Voice<Tone::High> hi;
    printf("%d %d %d %d\n", lo.level(), hi.level(), lo.high() ? 1 : 0, hi.high() ? 1 : 0);
    return 0;
}
