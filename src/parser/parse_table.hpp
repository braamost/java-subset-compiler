#pragma once

#include "first_follow.hpp"
#include <map>
#include <string>
#include <utility>
#include <vector>

// Key: (nonterminal, lookahead token type). Empty means no production; more
// than one ID means an LL(1) conflict. IDs refer to Grammar::productions.
using ParseTable = std::map<std::pair<std::string, std::string>, std::vector<std::size_t>>;

class ParseTableBuilder {
public:
    ParseTable build(const Grammar& grammar, const FirstFollowSets& sets) const;
};
