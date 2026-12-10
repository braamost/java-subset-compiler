#include "../grammar.hpp"

#include <iostream>

int main() {
    // Starter smoke check; replace with parser cases as the modules are implemented.
    const Grammar grammar{"Program", {"Program"}, {"id"}, {}};
    if (grammar.start_symbol != "Program" || grammar.nonterminals.size() != 1) {
        std::cerr << "FAIL: grammar structures are not initialized correctly\n";
        return 1;
    }
    std::cout << "PASS: parser project scaffold\n";
    return 0;
}
