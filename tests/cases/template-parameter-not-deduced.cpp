// A parameter that names no template parameter takes any argument that converts to it ([temp.arg.explicit]/6): a `const std::string &`
// given a literal, a `const Box<int> &` given an int, beside the parameters that are deduced.
#include <cstdio>
#include <string>
#include <vector>

template <class T>
std::string join(const std::vector<T> &v, const std::string &sep) {
    std::string out;
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) out += sep;
        out += v[i];
    }
    return out;
}

template <class T>
void line(const std::string &label, const T &value, const std::string &unit = "") {
    std::printf("%s=%d%s\n", label.c_str(), static_cast<int>(value), unit.c_str());
}

template <class T> struct Box {
    T v;
    Box(T x) : v(x) {}
};
template <class T> T scaled(T by, const Box<int> &b, Box<long> c) { return by * b.v + static_cast<T>(c.v); }
template <class T> int first(const Box<T> &, const Box<int> *p) { return p ? p->v : -1; }

struct Report {
    template <class T> int width(const std::string &name, T pad) const { return static_cast<int>(name.size()) + pad; }
};

template <class T>
void table(const std::vector<T> &names) {
    line("rows", names.size(), " rows");
    std::printf("[%s]\n", join(names, " | ").c_str());
}

int main() {
    std::vector<std::string> w;
    w.push_back("ab");
    w.push_back("cd");
    w.push_back("e");
    std::printf("%s\n", join(w, ", ").c_str());
    std::string dash = "-";
    std::printf("%s\n", join(w, dash).c_str());
    line("width", 12, "px");
    line("depth", 3.5);
    std::printf("%d %d\n", scaled(3, 4, 5L), first(Box<char>('a'), 0));
    std::printf("%d\n", Report().width("total", 2));
    table(w);
    return 0;
}
