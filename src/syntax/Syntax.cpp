// syntax::Tree - see Syntax.h.

#include "Syntax.h"
#include "../Source.h"

#include <algorithm>

namespace syntax {

const char *kindName(Kind k) {
    switch (k) {
        case Kind::IntLit: return "int";
        case Kind::FloatLit: return "float";
        case Kind::CharLit: return "char";
        case Kind::StringLit: return "string";
        case Kind::Name: return "name";
        case Kind::This: return "this";
        case Kind::WordLit: return "literal";
        case Kind::Unary: return "unary";
        case Kind::Postfix: return "postfix";
        case Kind::Binary: return "binary";
        case Kind::Assign: return "assign";
        case Kind::Conditional: return "conditional";
        case Kind::Comma: return "comma";
        case Kind::Call: return "call";
        case Kind::Subscript: return "subscript";
        case Kind::Member: return "member";
        case Kind::Cast: return "cast";
        case Kind::Sizeof: return "sizeof";
        case Kind::Paren: return "paren";
        case Kind::New: return "new";
        case Kind::Delete: return "delete";
        case Kind::Throw: return "throw";
        case Kind::Lambda: return "lambda";
        case Kind::Other: return "other";
        case Kind::Block: return "block";
        case Kind::ExprStmt: return "expr";
        case Kind::DeclStmt: return "decl";
        case Kind::Return: return "return";
        case Kind::If: return "if";
        case Kind::While: return "while";
        case Kind::Do: return "do";
        case Kind::For: return "for";
        case Kind::Switch: return "switch";
        case Kind::Case: return "case";
        case Kind::Default: return "default";
        case Kind::Break: return "break";
        case Kind::Continue: return "continue";
        case Kind::Goto: return "goto";
        case Kind::Label: return "label";
        case Kind::Try: return "try";
        case Kind::Catch: return "catch";
        case Kind::Null: return "null";
        case Kind::Typedef: return "typedef";
        case Kind::Var: return "var";
        case Kind::Function: return "function";
        case Kind::MemInit: return "meminit";
    }
    return "?";
}

std::uint32_t StringTable::intern(const std::string &s) {
    std::unordered_map<std::string, std::uint32_t>::const_iterator it = index_.find(s);
    if (it != index_.end()) return it->second;
    const std::uint32_t i = static_cast<std::uint32_t>(strings_.size());
    strings_.push_back(s);
    index_[s] = i;
    return i;
}

NodeId Tree::add(Kind kind, const std::string &text, std::size_t pos, const std::vector<NodeId> &children) {
    Node n;
    n.kind = kind;
    n.first = static_cast<std::uint32_t>(children_.size());
    n.count = 0;
    n.text = strings_.intern(text);
    n.loc = static_cast<std::uint32_t>(pos);
    n.hasParent = false;
    n.dead = false;
    n.pattern = false;
    n.member = 0;
    n.marks = 0;
    for (std::size_t i = 0; i < children.size(); i++) {
        if (!children[i].valid()) continue;     // an operand the grammar did not record is left out
        children_.push_back(children[i]);
        nodes_[children[i].v].hasParent = true;
        n.count++;
    }
    nodes_.push_back(n);
    return NodeId(static_cast<std::uint32_t>(nodes_.size() - 1));
}

// A string's quotes are the dump's own, so a quote or a backslash in the spelling is written escaped.
static void quoted(std::string &out, const std::string &s) {
    out += '"';
    for (std::size_t i = 0; i < s.size(); i++) {
        if (s[i] == '"' || s[i] == '\\') out += '\\';
        if (s[i] == '\n') { out += "\\n"; continue; }
        out += s[i];
    }
    out += '"';
}

void Tree::dumpNode(std::string &out, NodeId id) const {
    const Node &n = nodes_[id.v];
    out += '(';
    out += kindName(n.kind);
    if (n.text != 0) { out += ' '; quoted(out, strings_.at(n.text)); }
    if ((n.marks & Typename) != 0) out += " typename";
    if ((n.marks & TypeDependent) != 0) out += " type-dependent";
    if ((n.marks & DependentName) != 0) out += " dependent-name";
    if ((n.marks & Unfound) != 0) out += " unfound";
    if ((n.marks & ValueDependent) != 0) out += " value-dependent";
    const std::unordered_map<std::uint32_t, std::vector<std::pair<std::uint32_t, std::uint32_t> > >::const_iterator f = found_.find(id.v);
    if (f != found_.end())
        for (std::size_t i = 0; i < f->second.size(); i++) { out += " found "; quoted(out, strings_.at(f->second[i].first)); }
    for (std::uint32_t i = 0; i < n.count; i++) {
        out += ' ';
        dumpNode(out, children_[n.first + i]);
    }
    out += ')';
}

std::vector<std::string> Tree::foundSymbols(NodeId id) const {
    std::vector<std::string> out;
    const std::unordered_map<std::uint32_t, std::vector<std::pair<std::uint32_t, std::uint32_t> > >::const_iterator f = found_.find(id.v);
    if (f != found_.end())
        for (std::size_t i = 0; i < f->second.size(); i++) out.push_back(strings_.at(f->second[i].second));
    return out;
}

std::vector<NodeId> Tree::adopt(std::size_t from, std::size_t lo, std::size_t hi) {
    std::vector<NodeId> out;
    std::unordered_map<std::uint64_t, std::size_t> at;     // location and pack member -> its place in `out`
    for (std::size_t i = from + 1; i < nodes_.size(); i++) {
        const Node &n = nodes_[i];
        if (n.hasParent || n.dead || n.loc < lo || n.loc > hi) continue;
        const std::uint64_t key = n.loc | static_cast<std::uint64_t>(n.member) << 32;
        // A rewound read records the same node again - the same kind and text at one location - and the later wins;
        // a lambda's replayed call operator, its `__invoke` and the lambda itself share a location and are three (M2.15).
        std::unordered_map<std::uint64_t, std::size_t>::const_iterator seen = at.find(key);
        if (seen != at.end() && nodes_[out[seen->second].v].kind == n.kind && nodes_[out[seen->second].v].text == n.text) {
            nodes_[out[seen->second].v].dead = true;
            out[seen->second] = NodeId(static_cast<std::uint32_t>(i));
            continue;
        }
        if (seen != at.end()) { out.push_back(NodeId(static_cast<std::uint32_t>(i))); continue; }
        at[key] = out.size();
        out.push_back(NodeId(static_cast<std::uint32_t>(i)));
    }
    return out;
}

void Tree::kill(std::size_t from) {
    for (std::size_t i = from + 1; i < nodes_.size(); i++) nodes_[i].dead = true;
}

void Tree::drop(std::size_t from, std::size_t lo, std::size_t hi) {
    for (std::size_t i = from + 1; i < nodes_.size(); i++)
        if (!nodes_[i].hasParent && nodes_[i].loc >= lo && nodes_[i].loc <= hi) nodes_[i].dead = true;
}

void Tree::markMember(std::size_t from, std::size_t m) {
    for (std::size_t i = from + 1; i < nodes_.size(); i++)
        if (!nodes_[i].hasParent && !nodes_[i].dead) nodes_[i].member = static_cast<std::uint32_t>(m + 1);
}

void Tree::revive(NodeId id) {
    nodes_[id.v].dead = false;
    for (std::uint32_t i = 0; i < nodes_[id.v].count; i++) revive(children_[nodes_[id.v].first + i]);
}

void Tree::markPattern(NodeId id) {
    nodes_[id.v].dead = nodes_[id.v].pattern = true;
    for (std::uint32_t i = 0; i < nodes_[id.v].count; i++) markPattern(children_[nodes_[id.v].first + i]);
}

bool Tree::holds(NodeId id, std::uint8_t marks) const {
    if (!id.valid()) return false;
    if ((nodes_[id.v].marks & marks) != 0) return true;
    for (std::uint32_t i = 0; i < nodes_[id.v].count; i++) if (holds(children_[nodes_[id.v].first + i], marks)) return true;
    return false;
}

int Tree::differs(NodeId a, NodeId b) const {
    const Node &x = nodes_[a.v];
    const Node &y = nodes_[b.v];
    // `T(a...)` of a class: the read spells the cast to the waiting type, the replay the constructor call it became.
    const auto constructed = [this](const Node &cast, const Node &call) {
        return cast.kind == Kind::Cast && call.kind == Kind::Call && call.count == cast.count + 1 &&
               nodes_[children_[call.first].v].kind == Kind::Name;
    };
    if (constructed(x, y) || constructed(y, x)) {
        const Node &cast = x.kind == Kind::Cast ? x : y, &call = x.kind == Kind::Cast ? y : x;
        int worst = 1;
        for (std::uint32_t i = 0; i < cast.count && worst < 2; i++)
            worst = std::max(worst, differs(children_[cast.first + i], children_[call.first + 1 + i]));
        return worst;
    }
    if (x.kind != y.kind || x.count != y.count) return 2;
    int worst = x.text != y.text ? 1 : 0;
    for (std::uint32_t i = 0; i < x.count && worst < 2; i++) {
        const int d = differs(children_[x.first + i], children_[y.first + i]);
        if (d > worst) worst = d;
    }
    return worst;
}

std::vector<NodeId> Tree::roots() const {
    std::vector<NodeId> out;
    for (std::size_t i = 1; i < nodes_.size(); i++)
        if (!nodes_[i].hasParent && !nodes_[i].dead) out.push_back(NodeId(static_cast<std::uint32_t>(i)));
    return out;
}

void Tree::dump(std::string &out, const Source &src) const {
    for (std::size_t i = 1; i < nodes_.size(); i++) {
        if (nodes_[i].hasParent || nodes_[i].dead) continue;
        out += src.where(nodes_[i].loc);
        out += ": ";
        dumpNode(out, NodeId(static_cast<std::uint32_t>(i)));
        out += '\n';
    }
    for (std::size_t i = 0; i < read_.size(); i++) {
        out += src.where(nodes_[read_[i].v].loc) + ": (read ";
        dumpNode(out, read_[i]);
        out += ")\n";
    }
    for (std::size_t i = 0; i < unread_.size(); i++) {
        out += src.where(unread_[i].first) + ": (unread ";
        quoted(out, unread_[i].second);
        out += ")\n";
    }
}

}   // namespace syntax
