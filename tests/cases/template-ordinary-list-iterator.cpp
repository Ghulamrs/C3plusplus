// A singly linked list with a nested iterator class, and algorithms written over iterators.
#include <cstdio>

template <class T>
class List {
    struct Node {
        T v;
        Node *next;
        Node(const T &x, Node *n) : v(x), next(n) {}
    };
    Node *head_;
    Node *tail_;

    List(const List &);
    List &operator=(const List &);

public:
    class iterator {
        Node *p_;

    public:
        iterator() : p_(0) {}
        explicit iterator(Node *p) : p_(p) {}
        T &operator*() const { return p_->v; }
        iterator &operator++() {
            p_ = p_->next;
            return *this;
        }
        iterator operator++(int) {
            iterator old(*this);
            p_ = p_->next;
            return old;
        }
        bool operator==(const iterator &o) const { return p_ == o.p_; }
        bool operator!=(const iterator &o) const { return p_ != o.p_; }
    };

    List() : head_(0), tail_(0) {}
    ~List() {
        while (head_) {
            Node *n = head_;
            head_ = head_->next;
            delete n;
        }
    }
    void push_back(const T &x) {
        Node *n = new Node(x, 0);
        if (tail_)
            tail_->next = n;
        else
            head_ = n;
        tail_ = n;
    }
    void push_front(const T &x) {
        head_ = new Node(x, head_);
        if (!tail_)
            tail_ = head_;
    }
    iterator begin() { return iterator(head_); }
    iterator end() { return iterator(); }
};

template <class It, class V>
It find(It a, It b, const V &v) {
    while (a != b) {
        if (*a == v)
            return a;
        ++a;
    }
    return b;
}

template <class It, class V>
int count(It a, It b, const V &v) {
    int n = 0;
    for (; a != b; ++a)
        if (*a == v)
            ++n;
    return n;
}

template <class It, class Out>
Out copy(It a, It b, Out o) {
    while (a != b)
        *o++ = *a++;
    return o;
}

template <class It, class V>
V sum(It a, It b, V s) {
    for (; a != b; ++a)
        s = s + *a;
    return s;
}

struct Point {
    int x, y;
    Point(int a, int b) : x(a), y(b) {}
};

bool operator==(const Point &a, const Point &b) { return a.x == b.x && a.y == b.y; }

int main() {
    List<int> l;
    for (int i = 0; i < 6; ++i)
        l.push_back(i % 3);
    l.push_front(9);
    for (List<int>::iterator i = l.begin(); i != l.end(); ++i)
        std::printf("%d ", *i);
    std::printf("\n");
    std::printf("count of 2: %d\n", count(l.begin(), l.end(), 2));
    std::printf("sum: %d\n", sum(l.begin(), l.end(), 0));
    List<int>::iterator at = find(l.begin(), l.end(), 1);
    std::printf("found %d", *at);
    ++at;
    std::printf(", next %d\n", *at);
    std::printf("missing: %d\n", find(l.begin(), l.end(), 42) == l.end() ? 1 : 0);

    int out[7];
    int *e = copy(l.begin(), l.end(), out);
    std::printf("copied %d, last %d\n", static_cast<int>(e - out), out[6]);
    std::printf("in array: %d\n", count(out, e, 0));

    List<Point> pts;
    pts.push_back(Point(1, 2));
    pts.push_back(Point(3, 4));
    pts.push_back(Point(1, 2));
    std::printf("points equal to (1,2): %d\n", count(pts.begin(), pts.end(), Point(1, 2)));
    List<Point>::iterator p = find(pts.begin(), pts.end(), Point(3, 4));
    (*p).x = 30;
    std::printf("%d %d\n", (*p).x, (*p).y);
    return 0;
}
