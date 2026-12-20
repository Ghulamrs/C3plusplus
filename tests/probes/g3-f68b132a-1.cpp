#include <cstdio>
#include <memory>
#include <string>
#include <vector>
int cp = 0;
struct Node {
    explicit Node(int v) : v_(v), d_(v * 0.5), s_(v, 'n') {}
    const int *value() const { return &v_; }
    int num() const { return v_; }
    double half() const { return d_; }
    long long wide() const { return (long long)v_ << 33; }
    char ch() const { return (char)('a' + v_); }
    bool odd() const { return v_ & 1; }
    std::string str() const { return s_; }
    const std::string &sref() const { return s_; }
    int v_; double d_; std::string s_;
};
template <class Args> static std::vector<const int *> values(const Args &args) { std::vector<const int *> out; for (std::size_t i = 0; i < args.size(); i++) out.push_back(args[i]->value()); return out; }
template <class Args> static std::vector<int> nums(const Args &args) { std::vector<int> out; for (std::size_t i = 0; i < args.size(); i++) out.push_back(args[i]->num()); return out; }
template <class Args> static std::vector<double> halves(const Args &args) { std::vector<double> out; for (std::size_t i = 0; i < args.size(); i++) { out.push_back(args[i]->half()); out.push_back(args[i]->num()); } return out; }
template <class Args> static std::vector<long long> wides(const Args &args) { std::vector<long long> out; for (std::size_t i = 0; i < args.size(); i++) out.push_back(args[i]->wide() + args[i]->num()); return out; }
template <class Args> static std::vector<unsigned char> chars(const Args &args) { std::vector<unsigned char> out; for (std::size_t i = 0; i < args.size(); i++) out.push_back(args[i]->ch()); return out; }
template <class Args> static std::vector<bool> odds(const Args &args) { std::vector<bool> out; for (std::size_t i = 0; i < args.size(); i++) out.push_back(args[i]->odd()); return out; }
template <class Args> static std::vector<std::string> strs(const Args &args) { std::vector<std::string> out; for (std::size_t i = 0; i < args.size(); i++) { out.push_back(args[i]->str()); out.push_back(args[i]->sref()); } return out; }
template <class Args> static std::vector<long> conv(const Args &args) { std::vector<long> out; for (std::size_t i = 0; i < args.size(); i++) out.push_back(args[i]->half()); return out; }
int main() {
    std::vector<std::unique_ptr<Node> > nodes;
    nodes.push_back(std::unique_ptr<Node>(new Node(4))); nodes.push_back(std::unique_ptr<Node>(new Node(9)));
    std::vector<std::shared_ptr<Node> > sh; sh.push_back(std::make_shared<Node>(3));
    std::vector<Node *> raw; raw.push_back(nodes[1].get()); raw.push_back(sh[0].get());
    std::vector<const int *> v = values(nodes), v2 = values(raw); std::vector<int> n = nums(sh); std::vector<double> h = halves(nodes); std::vector<long long> w = wides(raw);
    std::vector<unsigned char> c = chars(nodes); std::vector<bool> o = odds(raw); std::vector<std::string> s = strs(sh); std::vector<long> l = conv(nodes);
    std::printf("%d %d %d %d %d %g %g %lld %lld %c%c %d%d %s %s %d %ld %ld\n", (int)v.size(), *v[0], *v[1], *v2[1], n[0], h[0], h[3], w[0], w[1], c[0], c[1], (int)o[0], (int)o[1], s[0].c_str(), s[1].c_str(), (int)s.size(), l[0], l[1]);
    return 0;
}
