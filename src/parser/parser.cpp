#include "parser.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <sstream>

Parser::Parser(const Grammar& grammar, const FirstFollowSets& sets,
               const ParseTable& table, Scanner& scanner)
    : grammar_(grammar), sets_(sets), table_(table), scanner_(scanner) {}

ParseResult Parser::parse() {
    ParseResult result;
    if (grammar_.start_symbol.empty() || grammar_.productions.empty()) {
        result.errors.push_back("Parse Error: Grammar has no start symbol or productions");
        return result;
    }

    std::vector<GrammarSymbol> stack{
        {SymbolKind::terminal, kEndOfInput},
        {SymbolKind::nonterminal, grammar_.start_symbol}
    };
    std::vector<GrammarSymbol> current_derivation{
        {SymbolKind::nonterminal, grammar_.start_symbol}
    };
    std::optional<ScannedToken> lookahead;

    auto render = [](const std::vector<GrammarSymbol>& symbols) {
        if (symbols.empty()) return std::string(kEpsilon);
        std::ostringstream output;
        for (std::size_t i = 0; i < symbols.size(); ++i) {
            if (i) output << ' ';
            output << symbols[i].name;
        }
        return output.str();
    };

    result.derivation.push_back(render(current_derivation));
    lookahead = scanner_.nextToken();

    while (!stack.empty()) {
        const GrammarSymbol top = stack.back();
        const std::string token_type = lookahead ? lookahead->type : kEndOfInput;
        const std::string found = lookahead
            ? "'" + lookahead->type + "' (" + lookahead->lexeme + ")"
            : "end of input";

        if (top.kind == SymbolKind::terminal) {
            if (top.name == kEndOfInput) {
                while (lookahead) {
                    result.errors.push_back("Parse Error: Unexpected token: '" +
                                            lookahead->type + "' (" + lookahead->lexeme + ")");
                    lookahead = scanner_.nextToken();
                }
                stack.pop_back();
                break;
            }
            if (top.name != kEndOfInput && lookahead && top.name == lookahead->type) {
                stack.pop_back();
                lookahead = scanner_.nextToken();
                continue;
            }
            result.errors.push_back("Parse Error: Expected terminal '" + top.name +
                                    "'; found " + found);
            stack.pop_back();
            continue;
        }

        const auto entry = table_.find({top.name, token_type});
        if (entry == table_.end() || entry->second.empty()) {
            result.errors.push_back("Parse Error: No production for nonterminal '" + top.name +
                                    "'; found " + found);
            const auto follow = sets_.follow.find(top.name);
            if (!lookahead || (follow != sets_.follow.end() && follow->second.count(token_type))) {
                stack.pop_back();
                const auto symbol = std::find_if(
                    current_derivation.begin(), current_derivation.end(),
                    [](const GrammarSymbol& item) { return item.kind == SymbolKind::nonterminal; });
                if (symbol != current_derivation.end()) current_derivation.erase(symbol);
            } else {
                lookahead = scanner_.nextToken();
            }
            continue;
        }
        if (entry->second.size() != 1) {
            result.errors.push_back("Parse Error: Ambiguous table entry for nonterminal '" +
                                    top.name + "'; found " + found);
            return result;
        }

        const Production& production = grammar_.productions.at(entry->second.front());
        stack.pop_back();
        for (auto symbol = production.right.rbegin(); symbol != production.right.rend(); ++symbol)
            stack.push_back(*symbol);

        const auto current_nonterminal = std::find_if(
            current_derivation.begin(), current_derivation.end(),
            [](const GrammarSymbol& item) { return item.kind == SymbolKind::nonterminal; });
        const auto index = static_cast<std::size_t>(current_nonterminal - current_derivation.begin());
        current_derivation.erase(current_nonterminal);
        current_derivation.insert(current_derivation.begin() + static_cast<std::ptrdiff_t>(index),
                                  production.right.begin(), production.right.end());
        result.derivation.push_back(render(current_derivation));
    }

    for (unsigned char error : scanner_.lexicalErrors())
        result.errors.push_back(describeLexicalError(error));

    result.accepted = stack.empty() && !lookahead && result.errors.empty();
    return result;
}
