#include "grammar_reader.hpp"

#include <cctype>
#include <fstream>
#include <istream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::string trim(const std::string& s) {
    std::size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

std::size_t find_rule_separator(const std::string& line) {
    bool in_quotes = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (in_quotes) {
            if (line[i] == '\\' && i + 1 < line.size()) {
                ++i;
            } else if (line[i] == '\'') {
                in_quotes = false;
            }
        } else {
            if (line[i] == '\'') {
                in_quotes = true;
            } else if (i + 2 < line.size() && line[i] == ':' && line[i + 1] == ':' && line[i + 2] == '=') {
                return i;
            }
        }
    }
    return std::string::npos;
}

std::vector<std::string> split_alternatives(const std::string& rhs) {
    std::vector<std::string> alts;
    std::string current;
    bool in_quotes = false;
    for (std::size_t i = 0; i < rhs.size(); ++i) {
        char c = rhs[i];
        if (in_quotes) {
            current += c;
            if (c == '\\' && i + 1 < rhs.size()) {
                current += rhs[++i];
            } else if (c == '\'') {
                in_quotes = false;
            }
        } else if (c == '\'') {
            in_quotes = true;
            current += c;
        } else if (c == '\\' && i + 1 < rhs.size()) {
            current += c;
            current += rhs[++i];
        } else if (c == '|') {
            alts.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    if (in_quotes) {
        throw std::runtime_error("Unterminated terminal literal in RHS");
    }
    alts.push_back(current);
    return alts;
}

std::vector<GrammarSymbol> parse_alternative(
    const std::string& alt,
    std::vector<std::string>& nonterminals,
    std::set<std::string>& seen_nonterminals,
    std::vector<std::string>& terminals,
    std::set<std::string>& seen_terminals) {
    std::string trimmed = trim(alt);
    if (trimmed.empty()) {
        throw std::runtime_error("Empty alternative in production");
    }

    std::vector<GrammarSymbol> symbols;
    std::size_t i = 0;
    while (i < trimmed.size()) {
        if (std::isspace(static_cast<unsigned char>(trimmed[i]))) {
            ++i;
            continue;
        }

        if (trimmed[i] == '\'') {
            ++i;
            std::string name;
            bool closed = false;
            while (i < trimmed.size()) {
                if (trimmed[i] == '\\') {
                    ++i;
                    if (i >= trimmed.size()) {
                        throw std::runtime_error("Trailing backslash in terminal literal");
                    }
                    name += trimmed[i++];
                } else if (trimmed[i] == '\'') {
                    closed = true;
                    ++i;
                    break;
                } else {
                    name += trimmed[i++];
                }
            }
            if (!closed) {
                throw std::runtime_error("Unterminated terminal literal");
            }
            if (name.empty()) {
                throw std::runtime_error("Empty terminal literal");
            }
            if (seen_terminals.insert(name).second) {
                terminals.push_back(name);
            }
            symbols.push_back({SymbolKind::terminal, name});
        } else {
            std::string token;
            while (i < trimmed.size() &&
                   !std::isspace(static_cast<unsigned char>(trimmed[i])) &&
                   trimmed[i] != '\'') {
                if (trimmed[i] == '\\') {
                    if (i + 1 >= trimmed.size()) {
                        throw std::runtime_error("Trailing backslash in symbol");
                    }
                    token += trimmed[i];
                    token += trimmed[i + 1];
                    i += 2;
                } else {
                    token += trimmed[i++];
                }
            }
            if (token == kEpsilon) {
                continue;
            }
            if (seen_nonterminals.insert(token).second) {
                nonterminals.push_back(token);
            }
            symbols.push_back({SymbolKind::nonterminal, token});
        }
    }

    return symbols;
}

void add_rule(
    const std::string& lhs,
    const std::string& rhs,
    Grammar& grammar,
    std::set<std::string>& seen_nonterminals,
    std::set<std::string>& seen_terminals) {
    if (grammar.start_symbol.empty()) {
        grammar.start_symbol = lhs;
    }
    if (seen_nonterminals.insert(lhs).second) {
        grammar.nonterminals.push_back(lhs);
    }

    for (const std::string& alt : split_alternatives(rhs)) {
        std::vector<GrammarSymbol> right = parse_alternative(
            alt,
            grammar.nonterminals,
            seen_nonterminals,
            grammar.terminals,
            seen_terminals);
        grammar.productions.push_back({grammar.productions.size(), lhs, std::move(right)});
    }
}

}

Grammar GrammarReader::read(std::istream& input) const {
    Grammar grammar;
    std::set<std::string> seen_nonterminals;
    std::set<std::string> seen_terminals;

    std::string current_lhs;
    std::string current_rhs;
    bool has_rule = false;

    std::string line;
    while (std::getline(input, line)) {
        std::string trimmed = trim(line);
        if (trimmed.empty()) {
            continue;
        }

        std::size_t sep = find_rule_separator(trimmed);
        if (sep != std::string::npos) {
            if (has_rule) {
                add_rule(current_lhs, current_rhs, grammar, seen_nonterminals, seen_terminals);
            }
            current_lhs = trim(trimmed.substr(0, sep));
            if (current_lhs.empty()) {
                throw std::runtime_error("Empty LHS in production");
            }
            
            if (current_lhs.find(' ') != std::string::npos) {
                throw std::runtime_error("Invalid LHS: " + current_lhs + " Should have no spaces");
            }
        
            current_rhs = trimmed.substr(sep + 3);
            has_rule = true;
        } else {
            if (!has_rule) {
                throw std::runtime_error("Expected '::=' in production: " + trimmed);
            }
            current_rhs += ' ';
            current_rhs += trimmed;
        }
    }

    if (has_rule) {
        add_rule(current_lhs, current_rhs, grammar, seen_nonterminals, seen_terminals);
    }

    if (grammar.productions.empty()) {
        throw std::runtime_error("Grammar contains no productions");
    }

    return grammar;
}
