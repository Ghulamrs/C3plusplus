#include <cstdio>
#include <functional>
#include <utility>

struct K { int v; };
struct Big { int a[5]; };

int kval(K k) { return k.v; }
int bigSum(Big b, int s) { return b.a[0] + b.a[4] + s; }
void bump(K k, int &out) { out += k.v; }

template <class R, class... A> struct Held {
    R (*call_)(A...);
    R operator()(A... a) const { return call_(a...); }
};

template <class F, class... A> int through(void *p, A &&... a) { return (*static_cast<F *>(p))(std::forward<A>(a)...); }

template <class T> struct Box {
    int (*f)(T);
    int run(T t) const { return f(t); }
    int local(T t) const { int (*g)(T) = f; return g(t); }
};

template <class T> int viaMember(const Box<T> &b, T t) { return b.f(t); }

int main() {
    K k = {7};
    Big g = {{1, 2, 3, 4, 5}};
    Held<int, K> h = {kval};
    Held<int, Big, int> hb = {bigSum};
    int (*fp)(K) = kval;
    Box<K> b = {kval};
    std::function<int(K)> fk = kval;
    std::function<int(Big, int)> fb = bigSum;
    std::function<void(K, int &)> fv = bump;
    int out = 1;
    fv(k, out);
    std::printf("%d %d %d %d %d %d %d %d %d\n", h(k), hb(g, 10), through<int (*)(K)>(&fp, k), b.run(k), b.local(k),
                viaMember(b, k), fk(k), fb(g, 3), out);
    return 0;
}
