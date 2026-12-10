#include "../lexer/lexer.hpp"
#include "first_follow.hpp"
#include "grammar_reader.hpp"
#include "parse_table.hpp"
#include "parser.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "Usage: parser RULES_FILE GRAMMAR_FILE SOURCE_FILE\n";
        return 2;
    }

    try {
        std::ifstream rules_input(argv[1]);
        std::ifstream grammar_input(argv[2]);
        std::ifstream source_input(argv[3], std::ios::binary);
        if (!rules_input) throw std::runtime_error("Cannot open rules file: " + std::string(argv[1]));
        if (!grammar_input) throw std::runtime_error("Cannot open grammar file: " + std::string(argv[2]));
        if (!source_input) throw std::runtime_error("Cannot open source file: " + std::string(argv[3]));

        LexerDefinition language(rules_input);
        const Grammar grammar = GrammarReader{}.read(grammar_input);
        const FirstFollowSets sets = FirstFollowCalculator{}.compute(grammar);
        const ParseTable table = ParseTableBuilder{}.build(grammar, sets);
        bool has_conflict = false;
        for (const auto& cell : table) {
            if (cell.second.size() > 1) {
                has_conflict = true;
                std::cerr << "Grammar is not LL(1): conflict for " << cell.first.first
                          << " with lookahead " << cell.first.second << '\n';
            }
        }

        std::cout << "Predictive parsing table\n";
        for (const auto& cell : table) {
            std::cout << "M[" << cell.first.first << ", " << cell.first.second << "] = ";
            if (cell.second.size() != 1) {
                std::cout << "conflict\n";
                continue;
            }
            const Production& production = grammar.productions.at(cell.second.front());
            std::cout << production.left << " ->";
            if (production.right.empty()) std::cout << " " << kEpsilon;
            for (const GrammarSymbol& symbol : production.right)
                std::cout << " " << (symbol.kind == SymbolKind::terminal ? "'" : "")
                          << symbol.name << (symbol.kind == SymbolKind::terminal ? "'" : "");
            std::cout << '\n';
        }
        if (has_conflict) return 1;

        Scanner scanner = language.scanner(source_input);
        const ParseResult result = Parser(grammar, sets, table, scanner).parse();
        for (const std::string& form : result.derivation) std::cout << form << '\n';
        for (const std::string& error : result.errors) std::cerr << error << '\n';
        return result.accepted ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 2;
    }
}
