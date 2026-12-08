// R5: a member call beside a candidate over a class that takes a temporary - include/string's `find(c, 0)` and
// `find(s.p(), from)`: the read asks the class's converting constructors as the replay does; a best candidate that
// asks one (`has`) still replays by name. On the ledger.
#define LF_BALANCE_ONLY
#include "lifetime.h"

template <class C>
struct Str {
    C buf_[8];
    int len_;
    Str();
    Str(const C *s);
    Str(const Str &o);
    template <class It> Str(It first, It last) : len_(0) { for (; first != last && len_ < 7; ++first) buf_[len_++] = *first; buf_[len_] = 0; lfBuilt(this, "Str"); }
    ~Str();
    const C *p() const { return buf_; }
    int find(C c, int from) const {
        for (int i = from; i < len_; i++)
            if (buf_[i] == c) return i;
        return -1;
    }
    int find(C c) const { return find(c, 0); }
    int find(const C *s, int from) const {
        int n = 0;
        while (s[n] != 0) n++;
        for (int i = from; i + n <= len_; i++) {
            int k = 0;
            while (k < n && buf_[i + k] == s[k]) k++;
            if (k == n) return i;
        }
        return -1;
    }
    int find(const C *s) const { return find(s, 0); }
    int find(const Str &s, int from) const { return find(s.p(), from); }
    int find(const Str &s) const { return find(s.p(), 0); }
    int count(const Str &s) const { return find(s) >= 0 ? 1 : 0; }
    int has(const C *s) const { return count(s); }
};

template <class C> Str<C>::Str() : len_(0) { buf_[0] = 0; lfBuilt(this, "Str"); }
template <class C> Str<C>::Str(const C *s) : len_(0) {
    while (s[len_] != 0 && len_ < 7) { buf_[len_] = s[len_]; len_++; }
    buf_[len_] = 0;
    lfBuilt(this, "Str");
}
template <class C> Str<C>::Str(const Str &o) : len_(o.len_) {
    for (int i = 0; i <= len_; i++) buf_[i] = o.buf_[i];
    lfBuilt(this, "Str");
}
template <class C> Str<C>::~Str() { lfGone(this, "Str"); }

int main() {
    lfWatch();
    {
        Str<char> a("hello");
        Str<char> b("ll");
        printf("%d %d %d %d\n", a.find('l'), a.find('z'), a.find("lo"), a.find("x"));
        printf("%d %d %d %d\n", a.find(b), a.find(b, 3), a.has("he"), a.has("q"));
    }
    {
        const int arr[] = { 3, 4, 5, 0 };
        const int pat[] = { 4, 5, 0 };
        Str<int> c(arr);
        Str<int> d(pat, pat + 2);
        printf("%d %d %d %d %d\n", c.find(5), c.find(9), c.find(pat), c.find(d), c.has(pat));
    }
    return 0;
}
