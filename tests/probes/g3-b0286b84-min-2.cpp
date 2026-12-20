#include <cstdio>
#include <memory>
#include <vector>
struct Node { int v; std::vector<std::shared_ptr<Node> > kids; Node() : v(3) {} };
int main() {
    std::shared_ptr<Node> root = std::make_shared<Node>();
    root->kids.push_back(std::make_shared<Node>());
    std::printf("%d %d\n", (int)root->kids.size(), root->kids[0]->v);
    return 0;
}
