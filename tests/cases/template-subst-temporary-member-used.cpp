// cx-m87au: `make(n).get()` in a made body - a member call on a call's class temporary whose destructor nothing had used yet:
// the temporary's own use of it is noted as a cast's is, and the temporary destroyed at the full expression's end (the ledger).
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct Held {
    int v;
    explicit Held(int n);
    Held(const Held &o);
    ~Held();
    int get() const;
};
Held::Held(int n) : v(n) { lfBuilt(this, "Held"); }
Held::Held(const Held &o) : v(o.v) { lfBuilt(this, "Held"); }
Held::~Held() { lfGone(this, "Held"); }
int Held::get() const { return v * 2; }

template <class T> struct Source {
    int base;
    T make(int n) const { return T(base + n); }
    int read(int n) const { return make(n).get(); }
    int sum(int n) const { return make(n).get() + make(n + 1).get(); }
    bool big(int n) const { return make(n).get() > 10; }
};

int main() {
    lfWatch();
    Source<Held> s = { 3 };
    printf("%d %d %d %d\n", s.read(1), s.sum(2), s.big(1) ? 1 : 0, s.big(4) ? 1 : 0);
    return 0;
}
