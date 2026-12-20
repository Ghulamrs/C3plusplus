// `held.str = r.raw;`: a class the read fixed, assigned a scalar only the binding types. Its operator= is chosen by the
// replay, in a member template of an ordinary class, a member of a class template and a function template alike.
#include <cstdio>

struct Str {
    const char *text;
    int set;
    Str() : text(""), set(0) {}
    Str &operator=(const char *s) { text = s, set++; return *this; }
};
struct Rec { const char *raw; };
struct Res { Str str; };

struct Plain {
    template <class R> void conv(const R &r) { held.str = r.raw; }
    Res held;
};
template <class R> struct Made {
    void conv(const R &r) { held.str = r.raw; }
    Res held;
};
template <class R> void set(Res &held, const R &r) { held.str = r.raw; }

int main() {
    Rec r = { "raw" }, q = { "other" };
    Plain p;
    p.conv(r);
    Made<Rec> m;
    m.conv(q);
    Res x;
    set(x, r);
    std::printf("%s %s %s %d\n", p.held.str.text, m.held.str.text, x.str.text, p.held.str.set + m.held.str.set + x.str.set);
    return 0;
}
