#include <cstdio>
#include <memory>
#include <vector>

struct Node {
    explicit Node(int v) : v_(v) {}
    const int *value() const { return &v_; }
    int v_;
};

template <class Args> static std::vector<const int *> values(const Args &args) {
    std::vector<const int *> out;
    for (std::size_t i = 0; i < args.size(); i++) out.push_back(args[i]->value());
    return out;
}

int main() {
    std::vector<std::unique_ptr<Node> > nodes;
    nodes.push_back(std::unique_ptr<Node>(new Node(4)));
    nodes.push_back(std::unique_ptr<Node>(new Node(9)));
    std::vector<const int *> v = values(nodes);
    std::printf("%d %d %d\n", (int)v.size(), *v[0], *v[1]);
    return 0;
}
