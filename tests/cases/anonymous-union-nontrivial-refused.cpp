// [class.union]/2: an anonymous union outside a class whose member's class has a constructor of its own has
// its default constructor deleted, so nothing can build it - clang: "call to implicitly-deleted default
// constructor". Refused by name at the member.
struct T { T(); ~T(); };
int main() { union { T t; int i; }; i = 1; return i; }
