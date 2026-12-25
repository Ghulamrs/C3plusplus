// A linked stack: each node built by `new Node(value, next)`, the node a private struct of the class template.
#include <cstdio>

template <class T>
class Stack {
    struct Node {
        T v;
        Node *below;
        Node(const T &x, Node *b) : v(x), below(b) {}
    };
    Node *top_;
    int depth_;

    Stack &operator=(const Stack &);

public:
    Stack() : top_(0), depth_(0) {}
    Stack(const Stack &o) : top_(0), depth_(0) {
        Node **link = &top_;
        for (const Node *n = o.top_; n; n = n->below) {
            *link = new Node(n->v, 0);
            link = &(*link)->below;
            ++depth_;
        }
    }
    ~Stack() {
        while (top_)
            pop();
    }
    void push(const T &x) {
        top_ = new Node(x, top_);
        ++depth_;
    }
    void pop() {
        Node *n = top_;
        top_ = n->below;
        delete n;
        --depth_;
    }
    T &top() { return top_->v; }
    bool empty() const { return top_ == 0; }
    int depth() const { return depth_; }
};

struct Frame {
    const char *name;
    int line;
    Frame(const char *n, int l) : name(n), line(l) {}
};

int main() {
    Stack<int> s;
    for (int i = 1; i <= 4; ++i)
        s.push(i * 10);
    Stack<int> copy(s);
    s.top() = 99;
    std::printf("depth %d top %d, copy depth %d top %d\n", s.depth(), s.top(), copy.depth(), copy.top());
    while (!copy.empty()) {
        std::printf("%d ", copy.top());
        copy.pop();
    }
    std::printf("\n");

    Stack<Frame> calls;
    calls.push(Frame("main", 3));
    calls.push(Frame("parse", 41));
    calls.push(Frame("expr", 107));
    while (!calls.empty()) {
        std::printf("%s:%d\n", calls.top().name, calls.top().line);
        calls.pop();
    }

    Stack<double> d;
    d.push(1.5);
    d.push(2.5);
    double sum = 0;
    for (; !d.empty(); d.pop())
        sum += d.top();
    std::printf("%.1f\n", sum);
    return 0;
}
