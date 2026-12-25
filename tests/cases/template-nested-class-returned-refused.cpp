// A member declared to return a pointer to one nested class and defined, outside, as returning one to another.
template <class T> struct Stack {
    struct Node { T v; };
    struct Other { T v; };
    Node node;
    Node *top();
};
template <class T> typename Stack<T>::Other *Stack<T>::top() { return 0; }
int main() { Stack<int> s; return s.top() != 0; }
