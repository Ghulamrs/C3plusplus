// R5-c step 25: a member call on a call's class result - `tree_.end().link()` as <map> and <set> call it, and
// `part(n).first(c)` as basic_string's `substr(pos, n).compare(s)`; each temporary under the ledger.
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct Node { int v; };

template <class T> struct Iter {
    Node *n_;
    explicit Iter(Node *n);
    Iter(const Iter &o);
    ~Iter();
    Node *link() const { return n_; }
    T value() const { return static_cast<T>(n_->v); }
};
template <class T> Iter<T>::Iter(Node *n) : n_(n) { lfBuilt(this, "Iter"); }
template <class T> Iter<T>::Iter(const Iter &o) : n_(o.n_) { lfBuilt(this, "Iter"); }
template <class T> Iter<T>::~Iter() { lfGone(this, "Iter"); }

template <class T> struct Tree {
    Node head_;
    Iter<T> end() { return Iter<T>(&head_); }
};

template <class T> struct Map {
    Tree<T> tree_;
    int at() { return tree_.end().link()->v; }
    T read() { return tree_.end().value(); }
    bool last(Node *n) { return n == tree_.end().link(); }
};

template <class C> struct Text {
    C c_[4];
    Text(const C *s);
    Text(const Text &o);
    ~Text();
    Text part(int n) const { Text t(c_); t.c_[n] = 0; return t; }
    int first(const C *s) const { return c_[0] == s[0] ? 1 : 0; }
    int test(int n, const C *s) const { return part(n).first(s); }
};
template <class C> Text<C>::Text(const C *s) { for (int i = 0; i < 4; i++) c_[i] = s[i]; lfBuilt(this, "Text"); }
template <class C> Text<C>::Text(const Text &o) { for (int i = 0; i < 4; i++) c_[i] = o.c_[i]; lfBuilt(this, "Text"); }
template <class C> Text<C>::~Text() { lfGone(this, "Text"); }

int main() {
    lfWatch();
    Map<int> m;
    m.tree_.head_.v = 42;
    Map<double> d;
    d.tree_.head_.v = 7;
    printf("%d %d %d\n", m.at(), m.last(&m.tree_.head_) ? 1 : 0, m.last(0) ? 1 : 0);
    printf("%d\n", static_cast<int>(d.read() * 2));
    Text<char> t("abc");
    printf("%d %d\n", t.test(2, "ax"), t.test(1, "bx"));
    return 0;
}
