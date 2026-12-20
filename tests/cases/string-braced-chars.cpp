#include <cstdio>
#include <string>

int main() {
    std::string s{'q', 'r'};
    std::string t = {'a', 'b', 'c'};
    std::string u(3, 'z');
    std::string w{"de"};
    std::string x = std::string{"fg"};
    std::printf("%s %d %s %s %s %s\n", s.c_str(), int(s.size()), t.c_str(), u.c_str(), w.c_str(), x.c_str());
}
