#include "matrixmultiply.h"

#include <algorithm>

namespace MatrixOps {

static void setError(std::string *error, const std::string &msg)
{
    if (error) {
        *error = msg;
    }
}

bool multiplyRowSafe(const Matrix &A,
                     const Matrix &B,
                     Matrix &C,
                     int row,
                     int colsB,
                     int commonDim,
                     std::string *error)
{
    if (row < 0 || row >= static_cast<int>(A.size()) || row >= static_cast<int>(C.size())) {
        setError(error, "Row index out of bounds");
        return false;
    }

    // Treat missing row sizes as 0 (ragged matrices supported).
    const auto &aRow = A[static_cast<size_t>(row)];
    auto &cRow = C[static_cast<size_t>(row)];

    const int safeColsB = std::max(0, colsB);
    const int safeCommonDim = std::max(0, commonDim);

    for (int j = 0; j < safeColsB; ++j) {
        double sum = 0.0;
        for (int k = 0; k < safeCommonDim; ++k) {
            if (k < static_cast<int>(aRow.size()) &&
                k < static_cast<int>(B.size()) &&
                j < static_cast<int>(B[static_cast<size_t>(k)].size())) {
                sum += aRow[static_cast<size_t>(k)] * B[static_cast<size_t>(k)][static_cast<size_t>(j)];
            }
        }

        if (j < static_cast<int>(cRow.size())) {
            cRow[static_cast<size_t>(j)] = sum;
        }
    }

    return true;
}

bool multiplyBaselineSafe(const Matrix &A,
                          const Matrix &B,
                          Matrix &C,
                          int colsB,
                          int commonDim,
                          std::string *error)
{
    const int nRows = static_cast<int>(A.size());
    for (int i = 0; i < nRows; ++i) {
        if (!multiplyRowSafe(A, B, C, i, colsB, commonDim, error)) {
            return false;
        }
    }
    return true;
}

} // namespace MatrixOps
