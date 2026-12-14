#include "first_follow.hpp"

#include <stdexcept>

namespace {

using TokenSet = std::set<std::string>;
using SymbolSets = std::map<std::string, TokenSet>;

bool add_tokens(TokenSet& destination, const TokenSet& source) {
    const auto old_size = destination.size();
    destination.insert(source.begin(), source.end());
    return destination.size() != old_size;
}

TokenSet first_of_sequence(const std::vector<GrammarSymbol>& right,
                           const SymbolSets& first, std::size_t start = 0) {
    TokenSet result;
    for (std::size_t i = start; i < right.size(); ++i) {
        const auto& symbol = right[i];
        if (symbol.kind == SymbolKind::terminal) {
            result.insert(symbol.name);
            return result;
        }
        const auto& tokens = first.at(symbol.name);
        for (const auto& token : tokens) {
            if (token != kEpsilon) result.insert(token);
        }
        if (!tokens.count(kEpsilon)) return result;
    }
    result.insert(kEpsilon);
    return result;
}

}

FirstFollowSets FirstFollowCalculator::compute(const Grammar& grammar) const {
    FirstFollowSets sets;
    for (const auto& production : grammar.productions) {
        sets.first[production.left];
        sets.follow[production.left];
    }
    if (!sets.first.count(grammar.start_symbol)) {
        throw std::invalid_argument("Start symbol has no productions: " + grammar.start_symbol);
    }
    for (const auto& production : grammar.productions) {
        for (const auto& symbol : production.right) {
            if (symbol.kind == SymbolKind::nonterminal && !sets.first.count(symbol.name)) {
                throw std::invalid_argument("Undefined nonterminal: " + symbol.name);
            }
        }
    }

    bool changed;
    do {
        changed = false;
        for (const auto& production : grammar.productions) {
            changed |= add_tokens(sets.first.at(production.left),
                                  first_of_sequence(production.right, sets.first));
        }
    } while (changed);

    sets.follow.at(grammar.start_symbol).insert(kEndOfInput);
    do {
        changed = false;
        for (const auto& production : grammar.productions) {
            for (std::size_t i = 0; i < production.right.size(); ++i) {
                const auto& symbol = production.right[i];
                if (symbol.kind == SymbolKind::terminal) continue;

                auto suffix_first = first_of_sequence(production.right, sets.first, i + 1);
                const bool nullable = suffix_first.erase(kEpsilon) != 0;
                auto& follow = sets.follow.at(symbol.name);
                changed |= add_tokens(follow, suffix_first);

                if (nullable) changed |= add_tokens(follow, sets.follow.at(production.left));
            }
        }
    } while (changed);
    return sets;
}
