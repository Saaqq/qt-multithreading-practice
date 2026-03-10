#ifndef MATRIXTYPES_H
#define MATRIXTYPES_H

#include <memory>
#include <vector>

// Keep types in the global namespace to avoid large refactors.
using Matrix = std::vector<std::vector<double>>;
using MatrixPtr = std::shared_ptr<Matrix>;

#endif // MATRIXTYPES_H
