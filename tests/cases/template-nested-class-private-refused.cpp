template <class T> class Queue {
    struct Node { T v; Node *next; Node(const T &x) : v(x), next(0) {} };
    Node *head_;
public:
    Queue() : head_(0) {}
    void push(const T &x) { Node *n = new Node(x); n->next = head_; head_ = n; }
};
int main() { Queue<int> q; q.push(1); Queue<int>::Node n(3); return n.v; }
