template <class T> class Queue {
    struct Node { T v; };
    Node head_;
public:
    Node *top() { return &head_; }
};
template <class T> int out(Queue<T> &q) { typename Queue<T>::Node *n = q.top(); return n != 0; }
int main() { Queue<int> q; return out(q); }
