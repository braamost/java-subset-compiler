#pragma once

#include "grammar.hpp"
#include <iosfwd>

class GrammarReader {
public:
    // Reads LHS ::= RHS productions. Bare names are nonterminals, quoted names
    // are token types, | separates alternatives, and \L is an empty RHS.
    // The first LHS becomes the start symbol.
    Grammar read(std::istream& input) const;
};
