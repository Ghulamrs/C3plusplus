#include <cstdio>
int dt = 0;
struct Node { int v; Node *next; };
struct Obj { int v; ~Obj() { dt++; } };
template <class T, int N> struct Blocks {
    T *map_[N]; T a_[N][4];
    void init() { for (int i = 0; i < N; i++) map_[i] = a_[i]; }
    T &operator[](int n) { int b = n / 4, i = n % 4; return map_[b][i]; }
    const T &operator[](int n) const { return map_[n / 4][n % 4]; }
    T *operator()(int n) { return map_[n / 4] + n % 4; }
    T &last() { return (*this)[N * 4 - 1]; }
    T ***self3(T ***p) { return p; }
    T &deep(T ***p, int a, int b, int c) { return p[a][b][c]; }
};
int main() {
    Blocks<int *, 2> p; p.init(); int x = 5, y = 6;
    p[5] = &x; p[0] = &y; *p[5] += 10; p.last() = &y;
    Blocks<Node, 3> n; n.init(); n[7].v = 70; n[7].next = &n[2]; n[2].v = 20;
    Blocks<float, 2> f; f.init(); f[3] = 1.5f; f[4] = f[3] * 3;
    float *fm = f.map_[0], **fmm = f.map_, ***f3 = &fmm;
    const Blocks<float, 2> &cf = f;
    { Blocks<Obj, 1> o; o.init(); o[2].v = 1; }
    std::printf("%d %d %d %d %g %g %g %d\n", *p[5], *p[0], *p.last(), n[7].next->v + n(7)->v, cf[4], f.deep(f3, 0, 1, 0), (double)fm[3], dt);
    return 0;
}
