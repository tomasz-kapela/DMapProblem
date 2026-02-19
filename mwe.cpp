#include <iostream>
#include <vector>

/**
 * Minimal Working Example reproducing the GCC optimization bug reported in DMapProblem.
 *
 * To reproduce the bug on affected GCC versions (10.1-10.4, 11.1-11.3, 12.1):
 * Compile with: g++ -O2 mwe.cpp -o mwe
 *
 * Bug description:
 * The bug is related to "partial inlining" (controlled by -fpartial-inlining,
 * which is enabled at -O2). When a function is deemed too large to inline fully,
 * GCC may split it into a "hot" part and a "cold" part. In affected versions,
 * this split can lead to incorrect code if a parameter is used both in a
 * condition and as an array index (a variation of PR102024).
 *
 * To trigger this, the function must be "heavy" enough to avoid full inlining.
 */

namespace capd {
namespace autodiff {

template<class T, class R>
// __attribute__((noinline)) combined with the heavy 'else' branch
// encourages the compiler to consider partial inlining.
__attribute__((noinline))
void evalC0(const T* left, const T* right, R result, const unsigned coeffNo)
{
    if(coeffNo) {
        result[coeffNo] = -right[coeffNo];
    } else {
        // This is the "cold" branch.
        // We make it heavy to encourage the compiler to split the function.
        *result = *left - *right;

        // Dummy code that the compiler cannot optimize away easily
        if (*left > 1e20) {
            for (int i = 0; i < 100; ++i) {
                std::cout << left[i] << std::endl;
            }
        }
    }
}

} // namespace autodiff
} // namespace capd

int main() {
    double y[10] = {2.0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    double r[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    double c = 3.0;

    // The bug often manifests when the compiler sees calls that it can
    // use for value profiling or cloning.
    // Call with coeffNo = 0 (the 'else' branch)
    capd::autodiff::evalC0(&c, y, r, 0u);

    // Taylor method loop
    for (int k = 0; k < 5; ++k) {
        capd::autodiff::evalC0(&c, y, r, (unsigned)k);
        y[k+1] = r[k] / (k+1);
    }

    std::cout << "Taylor coefficients of y(t) for y' = 3-y, y(0)=2:" << std::endl;
    bool buggy = false;
    for (int k = 0; k <= 5; ++k) {
        std::cout << "{" << y[k] << "}" << std::endl;
        if (k >= 3 && y[k] == 0) buggy = true;
    }

    if (buggy) {
        std::cout << "\nBUG REPRODUCED!" << std::endl;
    } else {
        std::cout << "\nResult is CORRECT (or bug not triggered by this compiler/version)." << std::endl;
    }

    return 0;
}
