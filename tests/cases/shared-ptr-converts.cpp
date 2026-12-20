// std::shared_ptr<const T> from a shared_ptr<T>, by construction and by assignment, sharing its count; and a
// shared_ptr<Base> from a Derived, the last owner destroying it as the Derived it was made.
#include <cstdio>
#include <memory>

struct Base { int id; explicit Base(int i) : id(i) {} ~Base() { std::printf("~Base%d ", id); } };
struct Derived : Base { explicit Derived(int i) : Base(i) {} ~Derived() { std::printf("~Derived%d ", id); } };

int main() {
    std::shared_ptr<Base> made = std::make_shared<Base>(1);
    std::shared_ptr<const Base> seen(made);
    std::shared_ptr<const Base> later;
    later = made;
    std::printf("%d %ld %d\n", seen->id, made.use_count(), later.get() == made.get());
    made.reset();
    seen.reset();
    std::printf("%ld | ", later.use_count());
    later = std::shared_ptr<const Base>();
    std::printf("| ");
    {
        std::shared_ptr<Base> b(new Derived(2));
        std::shared_ptr<const Base> c;
        c = std::move(b);
        std::printf("%d %ld ", (bool)b, c.use_count());
    }
    std::printf("\n");
    return 0;
}
