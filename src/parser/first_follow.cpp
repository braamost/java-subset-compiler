#include "first_follow.hpp"

#include <stdexcept>

FirstFollowSets FirstFollowCalculator::compute(const Grammar&) const {
    throw std::logic_error("FIRST/FOLLOW calculation is not implemented yet");
}
