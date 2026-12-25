// The friend is the template depth<U>(const Stack<U> &); an ordinary function of the same name, with another parameter, is not it.
// clang: "'count_' is a private member of 'Stack<int>'".
template <class T>
class Stack {
    int count_;
    template <class U> friend int depth(const Stack<U> &s);

public:
    Stack() : count_(0) {}
};
template <class U>
int depth(const Stack<U> &s) { return s.count_; }
int depth(const Stack<int> &s, int more) { return s.count_ + more; }
int main() {
    Stack<int> s;
    return depth(s) + depth(s, 1);
}
