#include <cstdio>
#include <iterator>
#include <memory>
#include <type_traits>
#include <vector>

int main() {
    std::vector<std::unique_ptr<int> > v;
    std::back_insert_iterator<std::vector<std::unique_ptr<int> > > out = std::back_inserter(v);
    *out = std::unique_ptr<int>(new int(4));
    std::unique_ptr<int> five(new int(5));
    *out++ = std::move(five);
    typedef std::iterator_traits<std::back_insert_iterator<std::vector<int> > > Traits;
    std::printf("%d %d %d %d\n", int(v.size()), *v[0], *v[1], int(std::is_same<Traits::value_type, void>::value));
}
