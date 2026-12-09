// R5 (m8r5e69): a held member body naming a static member of its own class and returning the class by value -
// basic_string's `substr(pos) { return substr(pos, npos); }` and `substr() { return substr(0, npos); }`; under the ledger.
#define LF_BALANCE_ONLY
#include "lifetime.h"

template <class C> struct Text {
    static const int npos = -1;
    C c_[8];
    int len_;
    Text(const C *s, int n);
    Text(const Text &o);
    ~Text();
    Text part(int pos, int n) const {
        if (pos > len_) pos = len_;
        int have = len_ - pos;
        Text r(c_ + pos, n < 0 || n > have ? have : n);
        return r;
    }
    Text part(int pos) const { return part(pos, npos); }
    Text part() const { return part(0, npos); }
    Text tail(int pos) const { return Text(c_ + pos, len_ - pos); }     // m8r5k48: a temporary built in the caller's object
    int first() const { return len_ > 0 ? c_[0] : 0; }
};
template <class C> Text<C>::Text(const C *s, int n) : len_(n) { for (int i = 0; i < n; i++) c_[i] = s[i]; lfBuilt(this, "Text"); }
template <class C> Text<C>::Text(const Text &o) : len_(o.len_) { for (int i = 0; i < 8; i++) c_[i] = o.c_[i]; lfBuilt(this, "Text"); }
template <class C> Text<C>::~Text() { lfGone(this, "Text"); }

int main() {
    lfWatch();
    Text<char> t("abcdef", 6);
    Text<char> a = t.part(2);
    Text<char> b = t.part();
    printf("%d %c %d %c\n", a.len_, a.first(), b.len_, b.first());
    Text<int> u(&t.len_, 1);
    printf("%d %d\n", u.part(0).first(), u.part().len_);
    printf("%d %c %d\n", t.tail(3).len_, t.tail(3).first(), u.tail(0).len_);
    return 0;
}
