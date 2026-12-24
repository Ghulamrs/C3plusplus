// [class.access]/1: a base's private member function is not reached from a class derived from it, by its name alone, through
// `Base<T>::` or an object; its own members, its friends and a class that redeclares it by a using-declaration reach it.
struct Open {
    int asks(Open &o) { return o.shut(); }
    friend struct Friend;
private:
    int shut() { return 1; }
};
struct Friend : Open { int f() { return shut() + Open::shut(); } };
class Held { protected: int kept() { return 2; } };
class Again : Held { using Held::kept; public: int g() { return kept(); } };
template <class T> struct Base { private: int f() { return 1; } };
template <class T> struct Derived : Base<T> { int g() { return Base<T>::f(); } };
int main() {
    Friend a; Again b; Derived<int> d;
    return a.asks(a) + a.f() + b.g() + d.g();
}
