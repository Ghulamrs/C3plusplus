// A recursion over a parameter pack whose last call is another overload, made from the one read of the body: the call names
// the template and the ordinary functions beside it, and where no template deduces the ordinary ones are ranked alone
// ([temp.dep.candidate], [over.match]); in an ordinary class's member template the member beside it as well.
extern "C" int printf(const char *, ...);

int total() { return 0; }
template <class T, class... Ts> int total(T first, Ts... rest) { return (int)first + total(rest...); }

// Two at a time: what is left over goes to one of three ordinary functions, chosen by its type.
int pairs() { return 1000; }
int pairs(long x) { return 2000 + (int)x; }
int pairs(char x) { return 3000 + (int)x; }
int pairs(const char *s) { return 4000 + s[0]; }
template <class A, class B, class... Ts> int pairs(A a, B b, Ts... rest) { return (int)a * (int)b + pairs(rest...); }

// One ordinary function, reached by a conversion.
int mean(double x) { return (int)(x * 2.5); }
template <class A, class B, class... Ts> int mean(A a, B b, Ts... rest) { return (int)(a + b) * 100 + mean(rest...); }

// An ordinary function as good as the template is the better one ([over.match.best]).
int depth(int x) { return x; }
template <class T, class... Ts> int depth(T first, Ts... rest) { return 100 + depth(rest...); }

// No pack: the recursion's own function, and the ordinary one that ends it.
int halve(char c) { return (int)c; }
template <class T> int halve(T n) { if (n > (T)1) return 1 + halve((T)(n / 2)); return halve((char)n); }

namespace lib {
int count() { return 7; }
template <class T, class... Ts> int count(const T &first, const Ts &... rest) { return (int)sizeof(first) * 10 + count(rest...); }
}

enum class Way { up, down };
template <class T> struct Held { T v; T get() const { return v; } };

struct Sum {
    int sum, calls;
    Sum();
    void put();
    void put(const char *s, int n, int m, int k);
    template <class T, class... Ts> void put(T v, Ts... more) { sum += (int)v; put(more...); }
    int shown(long n) const;
    int shown(Way w) const;
    template <class R> int show(const Held<R> &h) const { return shown(h.get()); }
    static int none();
    template <class T> int ended(T t) { put(); return sum + (int)t; }
};
Sum::Sum() : sum(0), calls(0) {}
void Sum::put() { calls++; }
void Sum::put(const char *s, int n, int m, int k) { sum += s[0] + n + m + k; }
int Sum::shown(long n) const { return 10 + (int)n; }
int Sum::shown(Way w) const { return w == Way::up ? 1 : 2; }
int Sum::none() { return 0; }

int main() {
    printf("%d %d\n", total(1, 2, 3), total('a', (short)2, 3LL, true));
    printf("%d\n", pairs(2, 3));
    printf("%d\n", pairs(2, 3, 5L));
    printf("%d\n", pairs(2, 3, 'a'));
    printf("%d\n", mean(1, 2, 3));
    printf("%d\n", pairs(2, 3, 4, 5, "b"));
    printf("%d %d\n", depth(1L, 2.0, 5), depth('a', 'b', 'c', 6));
    printf("%d %d\n", halve(40), halve(9L));
    printf("%d %d\n", lib::count('a', 2.0), lib::count(1));
    Sum s;
    s.put(5, 'b', 2.75);
    s.put(1);
    printf("%d %d\n", s.sum, s.calls);
    Held<int> h = { 4 };
    Held<Way> w = { Way::down };
    const int shown = s.show(h), way = s.show(w);
    printf("%d %d\n", shown, way);
    const int ended = s.ended('a');
    printf("%d %d\n", ended, s.calls);
    return 0;
}
