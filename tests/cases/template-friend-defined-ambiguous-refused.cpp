// Two friend operators defined in a class template, neither better for an int.
template <class T>
class Sum {
    T v_;

public:
    explicit Sum(const T &v) : v_(v) {}
    friend T operator+(const Sum &a, long n) { return a.v_ + static_cast<T>(n); }
    friend T operator+(const Sum &a, unsigned n) { return a.v_ + static_cast<T>(n); }
};

int main() {
    Sum<int> s(4);
    return s + 3;
}
