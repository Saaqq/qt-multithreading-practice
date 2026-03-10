#include "matrixvalidation.h"

#include <QElapsedTimer>

#include <cmath>

#include "matrixmultiply.h"

namespace MatrixValidation {

MatrixValidationReport validateFull(const Matrix &A,
                                    const Matrix &B,
                                    const Matrix &actual,
                                    double epsilon)
{
    MatrixValidationReport report;
    report.validated = true;

    QElapsedTimer timer;
    timer.start();

    if (A.size() != actual.size()) {
        report.message = "Validation failed: row count mismatch";
        report.elapsedMs = timer.elapsed();
        return report;
    }

    Matrix expected(A.size(), std::vector<double>(actual.empty() ? 0 : actual[0].size(), 0.0));
    for (size_t i = 0; i < actual.size(); ++i) {
        expected[i].assign(actual[i].size(), 0.0);
    }

    std::string err;
    const int colsB = actual.empty() ? 0 : static_cast<int>(actual[0].size());
    const int commonDim = A.empty() ? 0 : static_cast<int>(A[0].size());
    if (!MatrixOps::multiplyBaselineSafe(A, B, expected, colsB, commonDim, &err)) {
        report.message = QString("Validation failed: %1").arg(QString::fromUtf8(err.c_str()));
        report.elapsedMs = timer.elapsed();
        return report;
    }

    for (size_t i = 0; i < expected.size(); ++i) {
        if (i >= actual.size() || expected[i].size() != actual[i].size()) {
            report.message = "Validation failed: matrix shape mismatch";
            report.elapsedMs = timer.elapsed();
            return report;
        }

        for (size_t j = 0; j < expected[i].size(); ++j) {
            if (std::fabs(expected[i][j] - actual[i][j]) > epsilon) {
                report.mismatchRow = static_cast<int>(i);
                report.mismatchCol = static_cast<int>(j);
                report.expected = expected[i][j];
                report.actual = actual[i][j];
                report.message = QString("Validation failed at (%1, %2)")
                                     .arg(report.mismatchRow)
                                     .arg(report.mismatchCol);
                report.elapsedMs = timer.elapsed();
                return report;
            }
        }
    }

    report.passed = true;
    report.message = "Validation passed";
    report.elapsedMs = timer.elapsed();
    return report;
}

} // namespace MatrixValidation
