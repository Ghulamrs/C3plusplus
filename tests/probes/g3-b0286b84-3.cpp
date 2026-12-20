#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
struct Node { std::string name; std::vector<std::shared_ptr<Node> > kids; Node() {} Node(const std::string &n) : name(n) {} Node(const char *n, int reps) { for (int i = 0; i < reps; i++) name += n; } };
typedef std::map<std::string, std::vector<long long> > Table;
std::shared_ptr<Node> leaf(const std::string &n) { return std::make_shared<Node>(n); }
int main() {
    std::shared_ptr<Node> root = std::make_shared<Node>("ab", 2);
    root->kids.push_back(leaf("x")); root->kids.push_back(std::make_shared<Node>()); root->kids.push_back(std::make_shared<Node>(*root));
    Table t; t["k"].push_back(5); t["k"].push_back(6); t["z"].push_back(7);
    std::shared_ptr<Table> a = std::make_shared<Table>(), b = std::make_shared<Table>(t), c = std::make_shared<Table>(std::move(t));
    const Table &ct = *b;
    std::shared_ptr<const Table> d = std::make_shared<const Table>(ct);
    std::shared_ptr<std::pair<int, std::string> > p = std::make_shared<std::pair<int, std::string> >(3, "pq");
    std::shared_ptr<std::vector<std::string> > v = std::make_shared<std::vector<std::string> >(2, std::string("w"));
    std::shared_ptr<std::shared_ptr<Node> > pp = std::make_shared<std::shared_ptr<Node> >(root);
    std::printf("%s %d %s %d %d %d %d %lld %d %s %d %s %ld\n", root->name.c_str(), (int)root->kids.size(), root->kids[2]->name.c_str(), (int)root->kids[2]->kids.size(), (int)a->size(), (int)b->size(), (int)c->size(),
        (*c)["k"][1], (int)d->size(), p->second.c_str(), (int)v->size(), (*pp)->kids[0]->name.c_str(), root.use_count());
    return 0;
}
