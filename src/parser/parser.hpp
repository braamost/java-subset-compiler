#pragma once

#include "grammar.hpp"
#include "first_follow.hpp"
#include "parse_table.hpp"
#include "../lexer/scanner.hpp"
#include <string>
#include <vector>

struct ParseResult {
    bool accepted = false;
    std::vector<std::string> derivation;
    std::vector<std::string> errors;
};

class Parser {
public:
    Parser(const Grammar& grammar, const FirstFollowSets& sets,
           const ParseTable& table, Scanner& scanner);
    ParseResult parse();

private:
    const Grammar& grammar_;
    const FirstFollowSets& sets_;
    const ParseTable& table_;
    Scanner& scanner_;
};
