// A class template that befriends a class template and a function template: every specialization of each is the friend.
#include <cstdio>

template <class T>
class Stack {
    struct Node {
        T v;
        Node *next;
    };
    Node *top_;
    int count_;

    template <class U> friend class Inspector;
    template <class U> friend int depth(const Stack<U> &s);

public:
    Stack();
    ~Stack();
    void push(const T &v);
};

template <class T>
Stack<T>::Stack() : top_(0), count_(0) {}

template <class T>
Stack<T>::~Stack() {
    while (top_) {
        Node *n = top_;
        top_ = n->next;
        delete n;
    }
}

template <class T>
void Stack<T>::push(const T &v) {
    Node *n = new Node;
    n->v = v;
    n->next = top_;
    top_ = n;
    ++count_;
}

template <class U>
class Inspector {
public:
    U sum(const Stack<U> &s) const {
        U t = U();
        for (typename Stack<U>::Node *n = s.top_; n; n = n->next)
            t = t + n->v;
        return t;
    }
    // Inspector<int> is a friend of Stack<double> as well.
    int count(const Stack<double> &s) const { return s.count_; }
};

template <class U>
int depth(const Stack<U> &s) {
    int d = 0;
    for (typename Stack<U>::Node *n = s.top_; n; n = n->next)
        ++d;
    return d;
}

class Plain {
    int secret_;
    template <class U> friend class Inspector;
    template <class U> friend U reveal(const Plain &p, U scale);

public:
    explicit Plain(int s);
};

Plain::Plain(int s) : secret_(s) {}

template <class U>
U reveal(const Plain &p, U scale) {
    return p.secret_ * scale;
}

int main() {
    Stack<int> a;
    a.push(3);
    a.push(4);
    a.push(5);
    Stack<double> b;
    b.push(1.5);
    b.push(2.25);
    Inspector<int> i;
    Inspector<double> d;
    Plain p(7);
    std::printf("%d %d\n", i.sum(a), depth(a));
    std::printf("%.2f %d %d\n", d.sum(b), depth(b), i.count(b));
    std::printf("%d %.1f\n", reveal(p, 3), reveal(p, 0.5));
    return 0;
}
