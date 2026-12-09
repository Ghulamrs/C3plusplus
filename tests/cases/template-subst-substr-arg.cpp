// R5 (m8r5k26): <string>'s substr - `return Str(p() + pos, n > have ? have : n);`, a class temporary of a member type whose
// first argument is a built-in `+` over a call the body chose, beside a constructor template over two iterators that deduction
// drops (refused by name: its landing pads); find's `lib::same(p() + i, s, n)` across a using-declaration, made. Ledger 0.
#include "lifetime.h"
#include <cstring>

namespace raw { inline int same(const void *a, const void *b, unsigned n) { return std::memcmp(a, b, n); } }
namespace lib { using raw::same; }

template <class C> struct Str {
    C buf_[32];
    unsigned len_;
    Str(const C *s, unsigned n);
    template <class It> Str(It first, It last) : len_(0) {
        for (; first != last; ++first) buf_[len_++] = *first;
        buf_[len_] = 0;
        lfBuilt(this, "Str");
    }
    Str(const Str &o);
    ~Str();
    const C *p() const { return buf_; }
    Str substr(unsigned pos, unsigned n) const {
        if (pos > len_) pos = len_;
        unsigned have = len_ - pos;
        return Str(p() + pos, n > have ? have : n);
    }
    Str tail(unsigned pos) const { return Str(p() + pos, len_ - pos); }
    int findAt(const C *s, unsigned n) const {
        for (unsigned i = 0; i + n <= len_; i++)
            if (lib::same(p() + i, s, n * sizeof(C)) == 0) return (int)i;
        return -1;
    }
};
template <class C> Str<C>::Str(const C *s, unsigned n) : len_(n) {
    std::memcpy(buf_, s, n * sizeof(C));
    buf_[n] = 0;
    lfBuilt(this, "Str");
}
template <class C> Str<C>::Str(const Str &o) : len_(o.len_) {
    std::memcpy(buf_, o.buf_, sizeof buf_);
    lfBuilt(this, "Str");
}
template <class C> Str<C>::~Str() { lfGone(this, "Str"); }

int main() {
    lfWatch();
    {
        Str<char> s("abcdefgh", 8);
        Str<char> a = s.substr(2, 3), b = s.substr(5, 10), c = s.tail(6);
        printf("%s %u / %s %u / %s %u\n", a.buf_, a.len_, b.buf_, b.len_, c.buf_, c.len_);
        const char w[] = "xyz";
        Str<char> r(w, w + 3);
        Str<char> q = r.substr(1, 1);
        printf("%s %s %d %d %d\n", r.buf_, q.buf_, s.findAt("def", 3), s.findAt("h", 1), r.findAt("q", 1));
    }
    return 0;
}
