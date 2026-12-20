#include <cstdio>
#include <memory>
#include <string>
#include <utility>
int evals = 0;
static int next() { return ++evals; }
template <class T, class... A> std::unique_ptr<T> make_owned(A &&... args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }
template <class T, class... A> T *raw(A... args) { return new T(args...); }
struct Span { Span(int a, long b = 2, int c = -1) : a_(a), b_(b), c_(c) {} int a_; long b_; int c_; };
struct All { All(int a = 10, double b = 2.5, const char *c = "dflt") : a_(a), b_(b), c_(c) {} int a_; double b_; const char *c_; };
struct Side { Side(int a, int b = next(), int c = 30) : s(a * 10000 + b * 100 + c) {} int s; };
struct Over { Over(int a, long b = 7) : w(1), v(a + b) {} Over(int a, long b, int c, int d = 5) : w(2), v(a + b + c + d) {} Over(double a) : w(3), v((long)a) {} int w; long v; };
struct Str { Str(std::string a, const std::string &b = "bb", std::string c = std::string(3, 'c')) : s(a + b + c) {} std::string s; };
struct Ref { Ref(int &r, int k = 3) : v(r += k) {} int v; };
int main() {
    std::unique_ptr<Span> s3 = make_owned<Span>(1, 30L, 4), s2 = make_owned<Span>(1, 30L), s1 = make_owned<Span>(1), sc = make_owned<Span>('a', 5, (short)6);
    std::unique_ptr<All> a0 = make_owned<All>(), a1 = make_owned<All>(1), a2 = make_owned<All>(1, 2), a3 = make_owned<All>(1, 2, "three");
    std::unique_ptr<Side> d3 = make_owned<Side>(1, 2, 3), d2 = make_owned<Side>(1, 2), d1 = make_owned<Side>(1);
    std::unique_ptr<Over> o1 = make_owned<Over>(1), o2 = make_owned<Over>(1, 2L), o3 = make_owned<Over>(1, 2L, 3), o4 = make_owned<Over>(1, 2L, 3, 4), o5 = make_owned<Over>(2.5);
    std::unique_ptr<Str> t1 = make_owned<Str>("a"), t2 = make_owned<Str>("a", "b"), t3 = make_owned<Str>("a", "b", "c");
    int r = 1; std::unique_ptr<Ref> r1 = make_owned<Ref>(r), r2 = make_owned<Ref>(r, 10);
    Span *p3 = raw<Span>(7, 8L, 9), *p1 = raw<Span>(7); All *q = raw<All>(4, 5.5);
    std::printf("%d %ld %d|%ld %d|%ld %d|%d %ld %d|%d %g %s|%d %g|%g %s|%s\n", s3->a_, s3->b_, s3->c_, s2->b_, s2->c_, s1->b_, s1->c_, sc->a_, sc->b_, sc->c_, a0->a_, a0->b_, a0->c_, a1->a_, a1->b_, a2->b_, a2->c_, a3->c_);
    std::printf("%d %d %d %d|%d%ld %d%ld %d%ld %d%ld %d%ld|%s %s %s|%d %d %d|%ld %d %ld %d %g %s\n", d3->s, d2->s, d1->s, evals, o1->w, o1->v, o2->w, o2->v, o3->w, o3->v, o4->w, o4->v, o5->w, o5->v, t1->s.c_str(), t2->s.c_str(), t3->s.c_str(), r1->v, r2->v, r, p3->b_, p3->c_, p1->b_, p1->c_, q->b_, q->c_);
    delete p3; delete p1; delete q;
    return 0;
}
