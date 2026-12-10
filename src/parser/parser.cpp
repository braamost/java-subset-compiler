#include "parser.hpp"

#include <stdexcept>

Parser::Parser(const Grammar& grammar, const FirstFollowSets& sets,
               const ParseTable& table, Scanner& scanner)
    : grammar_(grammar), sets_(sets), table_(table), scanner_(scanner) {}

ParseResult Parser::parse() {
    (void)grammar_;
    (void)sets_;
    (void)table_;
    (void)scanner_;
    throw std::logic_error("Parser is not implemented yet");
}
