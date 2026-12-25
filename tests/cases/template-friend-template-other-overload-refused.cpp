// A befriended function template is one template: another overload of its name, with another signature, is no friend.
template <class T>
class Stack {
    int count_;

public:
    Stack() : count_(3) {}
    template <class U> friend int peek(Stack<U> &);
};

template <class U> int peek(Stack<U> &s) { return s.count_; }
template <class U> int peek(Stack<U> &s, int more) { return s.count_ + more; }

int main() {
    Stack<int> s;
    return peek(s) + peek(s, 1);
}
