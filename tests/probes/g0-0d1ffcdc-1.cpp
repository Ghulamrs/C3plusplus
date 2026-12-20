#include <cstdio>
#include <utility>
struct Add { int k; int operator()() const { return k; } int operator()(int a) const { return a + k; } int operator()(int a, double b) const { return a + (int)b + k; }
             int operator()(int a, double b, char c, long long d, float e, short f, unsigned g, double h) const { return a + (int)b + c + (int)d + (int)e + f + (int)g + (int)h + k; } };
int zero() { return 40; }
int one(long long a) { return (int)(a >> 32); }
int mul(int a, double b) { return a * (int)b; }
int eight(int a, double b, char c, long long d, float e, short f, unsigned g, double h) { return a - (int)b + c - (int)d + (int)(e * 2) - f + (int)g - (int)(h * 2); }
double mixed(float a, int b, double c, long d, float e, double f, double g, double h, double i, double j, int k) { return a + b + c + d + e + f + g + h + i + j + k; }
template <class F, class... A> struct Through {
    static int object(void *p, A... a) { return (*static_cast<F *>(p))(std::forward<A>(a)...); }
    static int pointer(F f, A... a) { return f(a...); }
    static int count() { return (int)sizeof...(A); }
};
template <class R, class... A> struct Held {
    R (*call_)(A...);
    R operator()(A... a) const { return call_(std::forward<A>(a)...); }
    R twice(A... a) const { R (*local)(A...) = call_; return local(a...) + call_(a...); }
};
int main() {
    Add add = {3};
    int (*f0)() = zero; int (*f2)(int, double) = mul;
    printf("%d %d %d %d %d\n", Through<Add>::object(&add), Through<Add, int>::object(&add, 4), Through<Add, int, double>::object(&add, 4, 5.5),
           Through<Add, int, double, char, long long, float, short, unsigned, double>::object(&add, 1, 2.5, 'c', 1LL << 3, 4.5f, (short)-6, 7u, 8.5), Through<Add, int, double>::count());
    printf("%d %d %d\n", Through<int (*)()>::object(&f0), Through<int (*)()>::pointer(zero), Through<int (*)(int, double), int, double>::object(&f2, 6, 2.0));
    Held<int> h0 = {zero}; Held<int, long long> h1 = {one}; Held<int, int, double> h2 = {mul};
    Held<int, int, double, char, long long, float, short, unsigned, double> h8 = {eight};
    Held<double, float, int, double, long, float, double, double, double, double, double, int> hm = {mixed};
    printf("%d %d %d %d %g\n", h0(), h1(7LL << 32), h2(7, 2.0), h8(1, 2.5, 'c', 9LL, 4.5f, (short)-6, 7u, 8.25), hm(1.5f, 2, 3.25, 4L, 5.5f, 6, 7, 8, 9, 10, 11));
    printf("%d %d %d %g\n", h0.twice(), h1.twice(3LL << 32), h8.twice(1, 2.5, 'c', 9LL, 4.5f, (short)-6, 7u, 8.25), hm.twice(1.5f, 2, 3.25, 4L, 5.5f, 6, 7, 8, 9, 10, 11));
    return 0;
}
