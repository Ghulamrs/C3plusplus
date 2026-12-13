// A member function called on a data member reached through implicit this - `edges.push_back(e)`, `blocks[f].succs.push_back(i)`,
// `counter_->bump(k)` - chosen on the member's class under the binding, a const member function's object const.
#include <stdio.h>
#include <vector>

struct Edge { int from, to; };
struct Block { std::vector<int> succs; };
struct Counter {
    int n;
    void bump(int k) { n += k; }
    int at(int k) { return n + k; }
    int at(int k) const { return n - k; }
};

template <class E> struct Flow {
    E pad_[2];
    std::vector<Block> blocks;
    std::vector<Edge> edges;
    Counter *counter_;
    Counter held_;
    void connect(int f, int t, E x) {
        Edge e;
        e.from = f, e.to = t;
        int id = static_cast<int>(edges.size());
        edges.push_back(e);
        blocks[f].succs.push_back(id);
        pad_[0] = x;
        counter_->bump(t);
        held_.bump(1);
    }
    int count() const { return static_cast<int>(edges.size()) * 10 + static_cast<int>(blocks.size()) + held_.at(1); }
    int peek() { return held_.at(1); }
};

int main() {
    Counter c;
    c.n = 0;
    Flow<char> a;
    a.counter_ = &c, a.held_.n = 0;
    a.blocks.resize(3);
    a.connect(0, 1, 'x');
    a.connect(1, 2, 'y');
    Flow<double> b;
    b.counter_ = &c, b.held_.n = 5;
    b.blocks.resize(2);
    b.connect(1, 0, 2.5);
    printf("%d %d %d %d %c %.1f %d %d %d\n", a.count(), b.count(), a.blocks[1].succs[0], a.edges[1].to, a.pad_[0], b.pad_[0], c.n,
           a.peek(), b.peek());
    return 0;
}
