// [temp.dep.type]/5: `typename Stack<T>::Node *` returned by a member defined in Stack itself is its own `Node *`, by pointer, by
// reference and const, beside one defined outside the class under the same name.
extern "C" int printf(const char *, ...);

template <class T> class Stack {
    struct Node { T v; Node *under; };
    Node nodes_[8];
    int n_;
public:
    Stack() : n_(0) {}
    void push(T v) { nodes_[n_].v = v; nodes_[n_].under = n_ != 0 ? &nodes_[n_ - 1] : 0; n_++; }
    typename Stack<T>::Node *top() { return &nodes_[n_ - 1]; }
    const typename Stack<T>::Node *base() const { return nodes_; }
    typename Stack<T>::Node &at(int i) { return nodes_[i]; }
    typename Stack<T>::Node *under();
    T second() { return top()->under->v; }
    T sum() const { T s = T(); for (int i = 0; i < n_; i++) s += base()[i].v; return s; }
    void bump(T by) { at(0).v += by; }
};
template <class T> typename Stack<T>::Node *Stack<T>::under() { return top()->under; }

int main() {
    Stack<int> i;
    Stack<double> d;
    for (int k = 1; k < 5; k++) i.push(k * k), d.push(k * 0.5);
    i.bump(10), d.bump(0.25);
    printf("%d %d %d %d\n", i.second(), i.sum(), i.top()->v, i.under()->under->v);
    printf("%.2f %.2f %.2f %.2f\n", d.second(), d.sum(), d.at(0).v, d.under()->v);
    return 0;
}
