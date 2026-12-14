#include "parse_table.hpp"

#include <algorithm>

namespace {

void addProductionId(std::vector<std::size_t>& cell, std::size_t production_id) {
    if (std::find(cell.begin(), cell.end(), production_id) == cell.end()) {
        cell.push_back(production_id);
    }
}

}

ParseTable ParseTableBuilder::build(const Grammar& grammar, const FirstFollowSets& sets) const {
    ParseTable table;

    for (const Production& production : grammar.productions) {
        std::set<std::string> rhs_first;
        bool derives_epsilon = true;

        for (const GrammarSymbol& symbol : production.right) {
            if (symbol.kind == SymbolKind::terminal) {
                if (symbol.name == kEpsilon) {
                    continue;
                }
                rhs_first.insert(symbol.name);
                derives_epsilon = false;
                break;
            }

            const auto first_it = sets.first.find(symbol.name);
            if (first_it == sets.first.end()) {
                derives_epsilon = false;
                break;
            }

            for (const std::string& terminal : first_it->second) {
                if (terminal != kEpsilon) {
                    rhs_first.insert(terminal);
                }
            }

            if (first_it->second.count(kEpsilon) == 0) {
                derives_epsilon = false;
                break;
            }
        }
        for (const std::string& terminal : rhs_first) {
            addProductionId(table[{production.left, terminal}], production.id);
        }

        if (derives_epsilon) {
            const auto follow_it = sets.follow.find(production.left);
            if (follow_it != sets.follow.end()) {
                for (const std::string& lookahead : follow_it->second) {
                    addProductionId(table[{production.left, lookahead}], production.id);
                }
            }
        }
    }

    return table;
}
