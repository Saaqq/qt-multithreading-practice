#ifndef MATRIXVALIDATION_H
#define MATRIXVALIDATION_H

#include <QtGlobal>
#include <QString>

#include "matrixtypes.h"

namespace MatrixValidation {

struct MatrixValidationReport {
    bool validated = false;
    bool passed = false;
    qint64 elapsedMs = 0;
    QString message;
    int mismatchRow = -1;
    int mismatchCol = -1;
    double expected = 0.0;
    double actual = 0.0;
};

MatrixValidationReport validateFull(const Matrix &A,
                                    const Matrix &B,
                                    const Matrix &actual,
                                    double epsilon = 1e-9);

} // namespace MatrixValidation

#endif // MATRIXVALIDATION_H
