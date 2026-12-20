#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
static int made, cmpP, cmpK;
struct Key {
    const char *t;
    Key(const char *s) : t(s) { made++; }
    bool operator==(const Key &o) const { cmpK++; return std::strcmp(t, o.t) == 0; }
};
struct Both {
    std::string s;
    bool operator==(const char *p) const { cmpP++; return s == p; }
    bool operator==(const std::string &o) const { cmpK += 100; return s == o; }
    bool operator!=(const char *p) const { return !(s == p); }
};
struct Tag { char c; };
bool operator==(const Tag &t, const char *p) { return t.c == p[0]; }
bool operator==(const char *p, const Tag &t) { return t.c == p[1]; }
bool operator<(const Tag &t, const char *p) { return t.c < p[0]; }
template <class I, class V> I findNe(I from, I to, const V &want) { for (; from != to; ++from) if (*from != want) return from; return to; }
template <class I, class V> I findRev(I from, I to, const V &want) { for (; from != to; ++from) if (want == *from) return from; return to; }
template <class I, class V> int below(I from, I to, const V &want) { int n = 0; for (; from != to; ++from) n += *from < want; return n; }
int main() {
    std::vector<std::string> parts;
    parts.push_back("a"); parts.push_back("_GLOBAL__N_1"); parts.push_back("zz");
    std::string *raw = &parts[0];
    char buf[3] = "zz";
    int r1 = (int)(std::find(parts.begin(), parts.end(), "_GLOBAL__N_1") - parts.begin()) * 100 + (int)(std::find(raw, raw + 3, "zz") - raw) * 10 + buf[0];
    int r2 = (int)std::count(raw, raw + 3, "a") * 100 + (int)(findNe(raw, raw + 3, "a") - raw) * 10 + (int)(findRev(raw, raw + 3, "zz") - raw);
    std::vector<Key> keys; keys.push_back("x"); keys.push_back("y");
    made = 0;
    int r3 = (int)(std::find(keys.begin(), keys.end(), "y") - keys.begin());
    int m3 = made;
    Both b[2]; b[0].s = "p"; b[1].s = "q";
    int r4 = (int)(std::find(b, b + 2, "q") - b) * 10 + (int)(findNe(b, b + 2, "p") - b);
    Tag t[3] = { { 'a' }, { 'b' }, { 'c' } };
    int r5 = (int)(std::find(t, t + 3, "b") - t) * 100 + (int)(findRev(t, t + 3, "xc") - t) * 10 + below(t, t + 3, "c");
    std::printf("%d %d %d m%d %d %d p%d k%d %d\n", r1, r2, r3, m3, r4, r5, cmpP, cmpK, 0);
    return 0;
}
