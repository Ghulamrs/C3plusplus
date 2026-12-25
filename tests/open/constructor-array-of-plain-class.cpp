// [class.base.init]/8: a written constructor beside a member array of a class nothing builds (no constructor, no destructor) - the array
// is left as it is. Refused in every mode: "outside the SSA lowering", Lowering::buildableLayout takes no array of a plainClass.
extern "C" int printf(const char *, ...);
struct Node { int v; Node *under; };
class Stack {
    Node nodes_[8];
    int n_;
public:
    Stack() : n_(0) {}
    void push(int v) { nodes_[n_].v = v; nodes_[n_].under = n_ != 0 ? &nodes_[n_ - 1] : 0; n_++; }
    int second() const { return nodes_[n_ - 1].under->v; }
};
int main() {
    Stack s;
    s.push(4);
    s.push(9);
    printf("%d\n", s.second());
    return 0;
}
