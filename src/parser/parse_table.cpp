#include "parse_table.hpp"

#include <stdexcept>

ParseTable ParseTableBuilder::build(const Grammar&, const FirstFollowSets&) const {
    throw std::logic_error("Predictive-table construction is not implemented yet");
}
