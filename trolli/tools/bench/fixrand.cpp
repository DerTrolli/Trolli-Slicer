// Only for tests: std::random_device always gives the same number, so fuzzy skin can be compared (with one core).
#include <random>
std::random_device::result_type std::random_device::_M_getval() { return 12345u; }
