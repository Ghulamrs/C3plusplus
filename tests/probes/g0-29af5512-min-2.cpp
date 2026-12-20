#include <cstdio>
struct V { int v; virtual int get() const { return v; } };
int vo(V v) { return v.get(); }
template <class T> struct Box {
    int (*f)(T);
    int run(T t) const { return f(t); }
};
int main() {
    V v; v.v = 9;
    Box<V> bv = {vo};
    printf("%d\n", bv.run(v));
    return 0;
}
