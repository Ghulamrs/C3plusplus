// [class.access]/4: an enumerator declared private is named through its class from outside it, in a class and in a class template.
struct Lamp { private: enum { Limit = 3 }; };
template <class T> struct Meter { private: enum { Limit = 3 }; };
template <class T> int most() { return Meter<T>::Limit; }
int main() { return most<int>() - Lamp::Limit; }
