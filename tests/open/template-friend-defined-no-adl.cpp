// A friend defined in a class template is found by ADL alone: a call with no argument of the class names nothing.
template <class T>
class Box {
    T held_;

public:
    explicit Box(const T &v) : held_(v) {}
    friend int twice(int n) { return n + n; }
    friend const T &peek(const Box &b) { return b.held_; }
};

int main() {
    Box<int> b(4);
    return twice(peek(b));
}
