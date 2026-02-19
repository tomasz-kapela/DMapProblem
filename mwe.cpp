#include <iostream>
#include <vector>

/**
 * Minimal Working Example reproducing the GCC optimization bug reported in DMapProblem.
 *
 * Bug description:
 * In GCC 10, 11, and 12 with -O2 optimization, the evalC0 function in the
 * ConstMinusVar namespace is miscompiled. For coeffNo > 0, it incorrectly
 * results in 0 instead of -right[coeffNo].
 *
 * The problem is localized in the if(coeffNo) branch.
 */

namespace capd {
namespace autodiff {

template<class T>
class AbstractNode {
public:
    T* left;
    T* right;
    T* result;
    virtual void evalC0(const int coeffNo) = 0;
    virtual ~AbstractNode() {}
};

namespace ConstMinusVar {
    template<class T, class R>
    inline void evalC0(const T* left, const T* right, R result, const unsigned coeffNo)
    {
        // problematic code from include/capd/autodiff/EvalSub.h
        if(coeffNo)
            result[coeffNo] = -right[coeffNo];
        else
            *result = *left - *right;
    }
}

template<class T>
class ConstMinusVarNode : public AbstractNode<T> {
public:
    void evalC0(const int coeffNo) override {
        ConstMinusVar::evalC0(this->left, this->right, this->result, (unsigned)coeffNo);
    }
};

} // namespace autodiff
} // namespace capd

int main() {
    using namespace capd::autodiff;
    int order = 5;
    int jetSize = order + 1;

    // Simulate CAPD's memory layout: all coefficients stored in a single array
    std::vector<double> data(3 * jetSize, 0.0);

    double* y_ptr = &data[0];             // Variable y coefficients
    double* const_ptr = &data[jetSize];    // Constant 3 coefficients
    double* res_ptr = &data[2 * jetSize];  // Result 3 - y coefficients

    y_ptr[0] = 2.0;      // Initial condition y(0) = 2
    const_ptr[0] = 3.0;  // Constant 3

    AbstractNode<double>* node = new ConstMinusVarNode<double>();
    node->left = const_ptr;
    node->right = y_ptr;
    node->result = res_ptr;

    // Simulate Taylor method for y' = 3 - y
    // The (k+1)-th coefficient of y is the k-th coefficient of (3-y) divided by (k+1)
    for (int k = 0; k < order; ++k) {
        node->evalC0(k);
        y_ptr[k+1] = res_ptr[k] / (k+1);
    }

    std::cout << "Taylor coefficients of y(t) for y' = 3-y, y(0)=2:" << std::endl;
    for (int k = 0; k <= order; ++k) {
        std::cout << "{" << y_ptr[k] << "}" << std::endl;
    }

    bool buggy = (y_ptr[3] == 0 && y_ptr[4] == 0 && y_ptr[5] == 0);
    if (buggy) {
        std::cout << "\nBUG REPRODUCED: Coefficients from y[3] onwards are 0!" << std::endl;
    } else {
        std::cout << "\nResult is CORRECT (or bug not triggered by this compiler)." << std::endl;
    }

    delete node;
    return 0;
}
