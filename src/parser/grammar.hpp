#pragma once

#include <cstddef>
#include <string>
#include <vector>

// These markers are used in FIRST/FOLLOW and the parsing stack. They are not
// terminals emitted by the scanner; epsilon is stored as an empty production RHS.
inline constexpr char kEpsilon[] = "\\L";
inline constexpr char kEndOfInput[] = "$";

enum class SymbolKind { terminal, nonterminal };

struct GrammarSymbol {
    SymbolKind kind;
    std::string name;
};

struct Production {
    std::size_t id; // Stable, zero-based index into Grammar::productions.
    std::string left;
    std::vector<GrammarSymbol> right;
};

struct Grammar {
    // The first LHS in the input grammar is the start symbol.
    std::string start_symbol;
    std::vector<std::string> nonterminals;
    std::vector<std::string> terminals;
    std::vector<Production> productions;
};
