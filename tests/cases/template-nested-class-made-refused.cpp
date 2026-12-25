template <class T> class Queue {
    struct Node { T v; Node(const T &x) : v(x) {} };
public:
    T twice(const T &x) { return Node(x).v + Node(x).v; }
};
int main() { Queue<int> q; return q.twice(1) + Queue<int>::Node(3).v; }
