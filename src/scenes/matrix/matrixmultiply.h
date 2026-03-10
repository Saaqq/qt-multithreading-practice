#ifndef MATRIXMULTIPLY_H
#define MATRIXMULTIPLY_H

#include "matrixtypes.h"

#include <string>

namespace MatrixOps {

// Safe multiply for a single row: C[row][j] = sum_k A[row][k] * B[k][j].
// - Missing/short rows are treated as 0 (keeps current worker behavior).
// - Returns false and sets error if row index is out of bounds for A/C.
bool multiplyRowSafe(const Matrix &A,
                     const Matrix &B,
                     Matrix &C,
                     int row,
                     int colsB,
                     int commonDim,
                     std::string *error = nullptr);

// Baseline single-thread multiply for full range [0, n).
// Intended for small matrices / correctness checking.
bool multiplyBaselineSafe(const Matrix &A,
                          const Matrix &B,
                          Matrix &C,
                          int colsB,
                          int commonDim,
                          std::string *error = nullptr);

} // namespace MatrixOps

#endif // MATRIXMULTIPLY_H
