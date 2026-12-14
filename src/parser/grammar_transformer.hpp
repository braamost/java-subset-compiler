#pragma once

#include "grammar.hpp"

class GrammarTransformer {
public:
    // Eliminates indirect and direct left recursion, then performs left
    // factoring to produce an equivalent grammar suitable for LL(1) parsing.
    Grammar transform(const Grammar& grammar) const;
};