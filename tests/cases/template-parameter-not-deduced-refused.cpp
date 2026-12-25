// The parameter that names no template parameter still has to take the argument: an int is no std::string.
#include <string>
template <class T> int width(const T &v, const std::string &name) { return v + static_cast<int>(name.size()); }
struct Plain { int n; };
int main() { Plain p = { 3 }; return width(1, p); }
