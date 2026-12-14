#include "../lexer/lexer.hpp"
#include "first_follow.hpp"
#include "grammar_reader.hpp"
#include "grammar_transformer.hpp"
#include "parse_table.hpp"
#include "parser.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

const char* usage = "Usage: parser [--transform] RULES_FILE GRAMMAR_FILE SOURCE_FILE\n";

std::ifstream open_input(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open input file: " + path);
    return input;
}

void print_sets(const std::string& label,
                const std::map<std::string, std::set<std::string>>& sets) {
    for (const auto& entry : sets) {
        std::cout << label << '(' << entry.first << ") = {";
        for (const auto& token : entry.second) std::cout << ' ' << token;
        std::cout << " }\n";
    }
}

bool print_table(const Grammar& grammar, const ParseTable& table) {
    bool is_ll1 = true;
    std::cout << "\nPredictive parsing table\n";
    for (const auto& cell : table) {
        if (cell.second.empty()) continue;
        std::cout << "M[" << cell.first.first << ", " << cell.first.second << "] = ";
        if (cell.second.size() > 1) {
            is_ll1 = false;
            std::cout << "conflict\n";
            std::cerr << "Grammar is not LL(1): conflict for " << cell.first.first
                      << " with lookahead " << cell.first.second << '\n';
            continue;
        }
        const auto& production = grammar.productions.at(cell.second.front());
        std::cout << production.left << " ->";
        if (production.right.empty()) std::cout << ' ' << kEpsilon;
        for (const auto& symbol : production.right) {
            const char* quote = symbol.kind == SymbolKind::terminal ? "'" : "";
            std::cout << ' ' << quote << symbol.name << quote;
        }
        std::cout << '\n';
    }
    return is_ll1;
}

int run(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--help") {
        std::cout << usage
                  << "Prints FIRST/FOLLOW, the predictive table, and the leftmost derivation.\n"
                  << "--transform removes left recursion and applies left factoring first.\n";
        return 0;
    }
    const bool transform = argc > 1 && std::string(argv[1]) == "--transform";
    const int first = transform ? 2 : 1;
    if (argc - first != 3) {
        std::cerr << usage;
        return 2;
    }

    auto rules_input = open_input(argv[first]);
    auto grammar_input = open_input(argv[first + 1]);
    auto source_input = open_input(argv[first + 2]);
    Grammar grammar = GrammarReader{}.read(grammar_input);
    if (grammar_input.bad()) throw std::runtime_error("Failed reading grammar file");
    if (transform) grammar = GrammarTransformer{}.transform(grammar);
    const auto sets = FirstFollowCalculator{}.compute(grammar);
    const auto table = ParseTableBuilder{}.build(grammar, sets);
    print_sets("FIRST", sets.first);
    print_sets("FOLLOW", sets.follow);
    const bool is_ll1 = print_table(grammar, table);
    if (!std::cout) throw std::runtime_error("Failed writing parser output");
    if (!is_ll1) return 1;

    LexerDefinition language(rules_input);
    std::set<std::string> token_types;
    for (const auto& rule : language.rules()) token_types.insert(rule.name);
    for (const auto& terminal : grammar.terminals) {
        if (!token_types.count(terminal)) {
            throw std::runtime_error("Grammar terminal '" + terminal +
                                     "' has no matching lexer token type");
        }
    }
    auto scanner = language.scanner(source_input);
    const auto result = Parser(grammar, sets, table, scanner).parse();
    if (source_input.bad()) throw std::runtime_error("Failed reading source file");
    std::cout << "\nLeftmost derivation\n";
    for (const auto& form : result.derivation) std::cout << form << '\n';
    for (const auto& error : result.errors) std::cerr << error << '\n';
    if (!std::cout) throw std::runtime_error("Failed writing parser output");
    return result.accepted ? 0 : 1;
}

}

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 2;
    }
}
