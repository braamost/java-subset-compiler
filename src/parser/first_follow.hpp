#pragma once

#include "grammar.hpp"
#include <map>
#include <set>
#include <string>

struct FirstFollowSets {
    // FIRST values contain scanner token types and kEpsilon where applicable.
    std::map<std::string, std::set<std::string>> first;
    // FOLLOW values contain scanner token types and kEndOfInput for the start symbol.
    std::map<std::string, std::set<std::string>> follow;
};

class FirstFollowCalculator {
public:
    FirstFollowSets compute(const Grammar& grammar) const;
};
