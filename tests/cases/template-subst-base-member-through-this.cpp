// A base's data member reached through `this`, `this->v_`, as __atomic_integral reaches __atomic_base's, made by the Typer from the class.
#include <cstdio>
template <class T> struct A { char tag_[3]; T a_; };
template <class T> struct B { double pad_; T b_; };
template <class T> struct C : A<T> { T c_; };
template <class T> struct D : C<T>, B<T> {
    T d_;
    T sum() const { return this->a_ + this->b_ + this->c_ + d_; }
    void set(T x) { this->a_ = x; this->b_ = x * 2; this->c_ = x * 3; d_ = x * 4; this->tag_[1] = 'q'; }
    T *where() { return &this->b_; }
    char tag() const { return this->tag_[1]; }
};
int main() {
    D<int> d; d.set(2);
    D<long long> e; e.set(10);
    *d.where() += 1;
    std::printf("%d %lld %c %d\n", d.sum(), e.sum(), d.tag(), d.b_);
    return 0;
}
