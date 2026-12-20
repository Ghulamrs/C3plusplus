#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

template <class T, class... A> std::unique_ptr<T> make_owned(A &&... args) { return std::unique_ptr<T>(new T(std::forward<A>(args)...)); }

struct Node {
    Node(std::string name, std::unique_ptr<int> callee, std::vector<int> args, bool variadic, int slot = 0)
        : name_(std::move(name)), callee_(std::move(callee)), args_(std::move(args)), variadic_(variadic), slot_(slot) {}
    std::string name_;
    std::unique_ptr<int> callee_;
    std::vector<int> args_;
    bool variadic_;
    int slot_;
};

struct Label {
    Label(const std::string &text, int width) : text_(text), width_(width) {}
    std::string text_;
    int width_;
};

int main() {
    std::vector<int> args(3, 1);
    std::unique_ptr<Node> n = make_owned<Node>("memset", nullptr, std::move(args), false, 4);
    std::unique_ptr<Label> l = make_owned<Label>("left", 7);
    std::printf("%s %d %d %d %d | %s %d\n", n->name_.c_str(), n->callee_ == nullptr, (int)n->args_.size(), (int)n->variadic_, n->slot_, l->text_.c_str(), l->width_);
    return 0;
}
