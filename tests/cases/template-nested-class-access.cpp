// [class.access]: a private or protected nested class of a class template named where it may be - in the class and its members
// defined outside, a friend, a class nested in it, one derived from it - and [temp.deduct]/8, a trial from outside dropped.
extern "C" int printf(const char *, ...);

template <class T> class Queue {
    struct Node { T v; Node *next; Node(const T &x) : v(x), next(0) {} };
    Node *head_;

public:
    typedef Node *Link;
    Queue() : head_(0) {}
    ~Queue();
    void push(const T &x) { typename Queue<T>::Node *n = new Node(x); n->next = head_; head_ = n; }
    Node *top() const { return head_; }
    int length(typename Queue<T>::Node *from) const;
    typename Queue<T>::Node *last();
    class Walk {
        typename Queue<T>::Node *at_;
    public:
        Walk(typename Queue<T>::Node *n) : at_(n) {}
        bool more() const { return at_ != 0; }
        T take() { typename Queue<T>::Node *was = at_; at_ = at_->next; return was->v; }
    };
    Walk walk() { return Walk(head_); }
    friend int first(const Queue<int> &q);
    friend class Peek;
};
template <class T> Queue<T>::~Queue() { while (head_ != 0) { typename Queue<T>::Node *n = head_; head_ = n->next; delete n; } }
template <class T> int Queue<T>::length(typename Queue<T>::Node *from) const { return from == 0 ? 0 : 1 + length(from->next); }
template <class T> typename Queue<T>::Node *Queue<T>::last() {
    typename Queue<T>::Node *n = head_;
    while (n != 0 && n->next != 0) n = n->next;
    return n;
}
int first(const Queue<int> &q) { Queue<int>::Node *n = q.top(); return n->v; }
class Peek { public: int second(const Queue<int> &q) { Queue<int>::Node *n = q.top()->next; return n->v; } };

template <class T> class List {
protected:
    struct Link { T v; int uses; };
public:
    struct Open { T v; };
};
template <class T> class Counted : public List<T> {
    typename List<T>::Link link_;
public:
    Counted(const T &v) { typename List<T>::Link l; l.v = v; l.uses = 0; link_ = l; }
    typename List<T>::Link *use();
};
template <class T> typename List<T>::Link *Counted<T>::use() { link_.uses++; return &link_; }
class Fixed : public List<int> { public: List<int>::Link at; List<int>::Link *put(int v); };
List<int>::Link *Fixed::put(int v) { List<int>::Link l; l.v = v; l.uses = 7; at = l; return &at; }

struct Plain { struct Node { int v; }; };
template <class C> const char *nodes(typename C::Node *) { return "public Node"; }
template <class C> const char *nodes(...) { return "none to name"; }

int main() {
    Queue<int> q;
    for (int i = 1; i < 5; i++) q.push(i * i);
    Queue<int>::Link l = q.top();
    Peek p;
    printf("%d %d %d %d %d\n", l->v, q.length(q.top()), q.last()->v, first(q), p.second(q));
    for (Queue<int>::Walk w = q.walk(); w.more();) printf("%d ", w.take());
    Counted<double> c(2.5);
    c.use();
    Fixed f;
    List<double>::Open o;
    o.v = 0.5;
    const int uses = c.use()->uses;
    printf("%.1f %d %d %d %.1f\n", c.use()->v, uses, f.put(3)->v, f.at.uses, o.v);
    printf("%s, %s\n", nodes<Queue<int> >(0), nodes<Plain>(0));
    return 0;
}
