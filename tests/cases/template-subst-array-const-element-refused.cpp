// A const member function writing an element of a member array: the element of a const object's array is const.
template <class T> class Board { T a_[2][2]; public: void put(const T &v) const { a_[0][1] = v; } };
struct Cell { int v; };
int main() { Board<Cell> b; Cell c = { 1 }; b.put(c); return 0; }
