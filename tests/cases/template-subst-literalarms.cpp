// R5-g: `c ? a_ : <literal>` in a class template's members, the literal's type its token's ([lex.icon] table 6, [lex.ccon],
// [lex.fcon]) - a suffix, a value past int, a hex past int, a char, a float - each arm's sizeof and value (-templates=subst).
#include <cstdio>

template <class T> struct Lit {
    T a_;
    char ch_;
    float f_;
    unsigned sLL(bool c) const { return sizeof(c ? a_ : 7LL); }
    long long vLL(bool c) const { return c ? a_ : 7LL; }
    unsigned sU(bool c) const { return sizeof(c ? a_ : 3u); }
    long long vU(bool c) const { return c ? a_ : 3u; }
    unsigned sHex(bool c) const { return sizeof(c ? a_ : 0x80000000); }
    long long vHex(bool c) const { return c ? a_ : 0x80000000; }
    unsigned sBig(bool c) const { return sizeof(c ? a_ : 5000000000); }
    long long vBig(bool c) const { return c ? a_ : 5000000000; }
    unsigned sCh(bool c) const { return sizeof(c ? ch_ : 'c'); }
    int vCh(bool c) const { return c ? ch_ : 'c'; }
    unsigned sF(bool c) const { return sizeof(c ? f_ : 1.5f); }
    double vF(bool c) const { return c ? f_ : 1.5f; }
};

int main() {
    Lit<int> l;
    l.a_ = -1; l.ch_ = 'x'; l.f_ = 0.25f;
    printf("%u %lld %lld\n", l.sLL(true), l.vLL(true), l.vLL(false));
    printf("%u %lld %lld\n", l.sU(true), l.vU(true), l.vU(false));
    printf("%u %lld %lld\n", l.sHex(true), l.vHex(true), l.vHex(false));
    printf("%u %lld %lld\n", l.sBig(true), l.vBig(true), l.vBig(false));
    printf("%u %d %d\n", l.sCh(true), l.vCh(true), l.vCh(false));
    printf("%u %.2f %.2f\n", l.sF(true), l.vF(true), l.vF(false));
    return 0;
}
