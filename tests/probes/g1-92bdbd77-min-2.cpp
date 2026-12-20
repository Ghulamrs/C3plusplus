#include <cstdio>
#include <string>
#include <vector>
struct Inner { std::string s; int arr[3]; };
struct Pad { int first; Inner in; double d; };
int main() {
    std::vector<Pad> out;
    std::string name = "ab";
    out.push_back(Pad{7, {name, {1, 2}}, 1.5});
    std::printf("%d %s %d %d\n", out[0].first, out[0].in.s.c_str(), out[0].in.arr[1], out[0].in.arr[2]);
    return 0;
}
