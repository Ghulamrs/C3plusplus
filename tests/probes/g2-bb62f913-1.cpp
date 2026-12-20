#include <cstdio>
#include <memory>
#include <string>
#include <utility>
template <class T, class... A> static std::unique_ptr<T> make_owned(A &&...args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }
template <class T, class A, class B> static T make2(A &&a, B &&b) { return T(std::forward<A>(a), std::forward<B>(b)); }
template <class F, class A> static int call(F f, A &&a) { return f(std::forward<A>(a)); }
template <class A> static int len(A &&a) { return (int)sizeof(std::forward<A>(a)); }
struct Name {
    std::string s; int n;
    explicit Name(const char *p) : s(p), n(0) {}
    Name(const char *p, const char *q) : s(p), n(1) { s += q; }
    Name(const char (&p)[3], int k) : s(p), n(k + 100) {}
    Name(const std::string &a, const int (&arr)[3]) : s(a), n(arr[0] + arr[1] + arr[2]) {}
    Name(const wchar_t *w, double d) : s("w"), n((int)d + (int)w[0]) {}
};
static int byRef(const int (&a)[3]) { return a[0] * 100 + a[2]; }
static int byPtr(const char *p) { return p[1]; }
static int byStr(const std::string &s) { return (int)s.size(); }
int main() {
    int arr[3] = { 1, 2, 3 };
    char buf[4] = "xyz";
    std::unique_ptr<Name> a = make_owned<Name>("abcdef");
    std::unique_ptr<Name> b = make_owned<Name>("ab", "cde");
    std::unique_ptr<Name> c = make_owned<Name>("ab", 7);
    std::unique_ptr<Name> d = make_owned<Name>(std::string("q"), arr);
    std::unique_ptr<Name> e = make_owned<Name>(buf);
    std::unique_ptr<Name> f = make_owned<Name>(L"A", 2.5);
    Name g = make2<Name>("gh", 5);
    std::unique_ptr<std::string> s = make_owned<std::string>("literal");
    std::printf("%s%d %s%d %s%d %s%d %s%d %s%d %s%d %s\n", a->s.c_str(), a->n, b->s.c_str(), b->n, c->s.c_str(), c->n, d->s.c_str(), d->n,
                e->s.c_str(), e->n, f->s.c_str(), f->n, g.s.c_str(), g.n, s->c_str());
    std::printf("%d %d %d %d %d %d\n", call(byRef, arr), call(byPtr, "mn"), call(byPtr, buf), call(byStr, "four"), len("12345"), len(arr));
    return 0;
}
