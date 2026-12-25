// A static local of a type parameter's type, its number no value of the class the instance gives.
struct Pair { int a, b; };
template <class T> int from() { static T v = 7; return sizeof(v) != 0; }
int main() { return from<int>() + from<Pair>(); }
