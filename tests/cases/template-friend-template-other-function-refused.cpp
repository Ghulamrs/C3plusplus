// [temp.friend]/1: the friend is the function template depth - not another template, and not a function of its name.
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
template <class U>
int height(const Stack<U> &s) { return s.count_; }
int main() {
    Stack<int> s;
    return depth(s) + height(s);
}
