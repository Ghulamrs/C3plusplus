// [temp.friend]/1: the friend is Inspector, every specialization of it - and no other class template.
// clang: "'count_' is a private member of 'Stack<int>'".
template <class T>
class Stack {
    int count_;
    template <class U> friend class Inspector;

public:
    Stack() : count_(0) {}
};
template <class U>
class Inspector {
public:
    int count(const Stack<U> &s) const { return s.count_; }
};
template <class U>
class Auditor {
public:
    int count(const Stack<U> &s) const { return s.count_; }
};
int main() {
    Stack<int> s;
    Inspector<int> i;
    Auditor<int> a;
    return i.count(s) + a.count(s);
}
