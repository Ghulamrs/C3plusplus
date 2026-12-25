#include "SignatureTable.h"

namespace sema {

void SignatureTable::push_back(const Signature &s) {
    if (size_ / block == blocks_.size()) {
        blocks_.push_back(std::unique_ptr<std::vector<Signature> >(new std::vector<Signature>()));
        blocks_.back()->reserve(block);
    }
    blocks_[size_ / block]->push_back(s);
    size_++;
}

void SignatureTable::cutTo(std::size_t n) {
    for (; size_ > n; size_--) blocks_[(size_ - 1) / block]->pop_back();
}

std::vector<Signature> SignatureTable::from(std::size_t n) const {
    std::vector<Signature> out;
    for (; n < size_; n++) out.push_back((*this)[n]);
    return out;
}

std::size_t SignatureTable::indexOf(const Signature *s) const {
    const std::less<const Signature *> before = std::less<const Signature *>();
    for (std::size_t b = 0; b < blocks_.size(); b++) {
        const Signature *const first = blocks_[b]->data();
        if (!before(s, first) && before(s, first + block)) return b * block + static_cast<std::size_t>(s - first);
    }
    return size_;
}

}
