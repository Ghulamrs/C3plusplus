// R5 (m8r5k1): a bound class's private member function called through its object from a member of a class template nested in it.
#include <stdio.h>

struct Outer {
    explicit Outer(int v);
    template <class T> struct Use {
        int twice(const T &o) const { return o.get() * 2; }
        int bump(T &o) { return o.add(3); }
    };
private:
    int get() const { return v_; }
    int add(int k) { v_ += k; return v_; }
    int v_;
};

Outer::Outer(int v) : v_(v) {}

int main() {
    Outer o(4);
    Outer::Use<Outer> u;
    printf("%d %d %d\n", u.twice(o), u.bump(o), u.twice(o));
    return 0;
}
