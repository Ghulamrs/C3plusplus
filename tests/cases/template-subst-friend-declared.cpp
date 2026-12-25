// [class.friend]: a class template with friends that are the same under every binding - an ordinary class, one not declared yet, a
// function declared before it and one declared by the friend alone - and `typename C<T>::Node` in its signatures.
extern "C" int printf(const char *, ...);

class Audit;
int total(int from);
template <class T> class Stack {
    struct Node { T v; Node *under; Node() : v(T()), under(0) {} };
    Node nodes_[8];
    int n_;
    friend class Audit;
    friend class Later;
    friend int total(int from);
    friend int deep(const Stack<int> &s);
public:
    Stack() : n_(0) {}
    void push(T v) { nodes_[n_].v = v; nodes_[n_].under = n_ != 0 ? &nodes_[n_ - 1] : 0; n_++; }
    typename Stack<T>::Node *top() { return &nodes_[n_ - 1]; }
    T value(const typename Stack<T>::Node *n) const { return n->v; }
    T second() { typename Stack<T>::Node *n = top(); return value(n->under); }
};
class Audit { public: template <class T> static int count(const Stack<T> &s) { return s.n_; } };
class Later { public: int first(const Stack<char> &s) { const Stack<char>::Node *n = &s.nodes_[0]; return n->v; } };
int total(int from) { Stack<int> s; s.push(from); s.push(from * 2); return s.nodes_[0].v + s.nodes_[1].v + s.n_; }
int deep(const Stack<int> &s) { return s.nodes_[s.n_ - 1].under->v; }

int main() {
    Stack<int> i;
    for (int k = 1; k < 5; k++) i.push(k * k);
    Stack<char> c;
    c.push('p');
    c.push('q');
    Later later;
    printf("%d %d %d %d\n", i.second(), deep(i), total(5), Audit::count(i) + Audit::count(c));
    printf("%c %c\n", c.second(), later.first(c));
    return 0;
}
