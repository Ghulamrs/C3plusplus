// The befriended template takes Stack<U> &: the overload taking const Stack<U> & is another template, and no friend.
// clang: "'count_' is a private member of 'Stack<int>'".
template <class T>
class Stack {
    int count_;
    template <class U> friend int peek(Stack<U> &);

public:
    Stack() : count_(3) {}
};
template <class U>
int peek(Stack<U> &s) { return s.count_; }
template <class U>
int peek(const Stack<U> &s) { return s.count_ + 1; }
int main() {
    Stack<int> s;
    const Stack<int> c;
    return peek(s) + peek(c);
}
