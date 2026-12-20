#include <cstdio>
struct Over {
    Over(int a, long b = 7) : w(1), v(a + b) {}
    Over(double a) : w(3), v((long)a) {}
    int w; long v;
};
template <class T, class A> T *make(A a) { return new T(a); }
int main() {
    Over *o = make<Over>(1);
    std::printf("%d %ld\n", o->w, o->v);
    delete o;
    return 0;
}
