// A friend defined in a class template gives access to that function alone, not to another of its name.
template <class T>
class Box {
    T held_;

public:
    explicit Box(const T &v) : held_(v) {}
    friend const T &peek(const Box &b) { return b.held_; }
};

static int peek(const Box<int> &b, int more) { return b.held_ + more; }

int main() {
    Box<int> b(4);
    return peek(b) + peek(b, 1);
}
