#include <cstdio>
#include <set>
int main() {
    std::set<int> st;
    st = { 3, 1, 2, 3 };
    std::printf("%d\n", (int)st.size());
    return 0;
}
