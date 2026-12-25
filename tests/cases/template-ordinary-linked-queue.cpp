// A linked queue as a user writes it: a private node struct nested in the class template.
#include <cstdio>

template <class T>
class Queue {
    struct Node {
        T v;
        Node *next;
        Node(const T &x) : v(x), next(0) {}
    };
    Node *head_;
    Node *tail_;
    int count_;

    Queue(const Queue &);
    Queue &operator=(const Queue &);

public:
    Queue() : head_(0), tail_(0), count_(0) {}
    ~Queue() {
        while (head_) {
            Node *n = head_;
            head_ = head_->next;
            delete n;
        }
    }
    void push(const T &x) {
        Node *n = new Node(x);
        if (tail_)
            tail_->next = n;
        else
            head_ = n;
        tail_ = n;
        ++count_;
    }
    bool empty() const { return head_ == 0; }
    int size() const { return count_; }
    const T &front() const { return head_->v; }
    void pop() {
        Node *n = head_;
        head_ = head_->next;
        if (!head_)
            tail_ = 0;
        delete n;
        --count_;
    }
};

struct Job {
    int id;
    double cost;
    Job(int i, double c) : id(i), cost(c) {}
};

int main() {
    Queue<int> q;
    for (int i = 1; i <= 5; ++i)
        q.push(i * i);
    std::printf("size %d front %d\n", q.size(), q.front());
    int sum = 0;
    while (!q.empty()) {
        sum += q.front();
        q.pop();
    }
    std::printf("sum %d size %d\n", sum, q.size());

    Queue<Job> jobs;
    jobs.push(Job(7, 1.5));
    jobs.push(Job(8, 2.25));
    jobs.push(Job(9, 4.0));
    double total = 0;
    while (!jobs.empty()) {
        const Job &j = jobs.front();
        std::printf("job %d %.2f\n", j.id, j.cost);
        total += j.cost;
        jobs.pop();
    }
    std::printf("total %.2f\n", total);

    Queue<const char *> words;
    words.push("first");
    words.push("second");
    std::printf("%s of %d\n", words.front(), words.size());
    return 0;
}
