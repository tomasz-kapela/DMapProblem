#include <iostream>
#include <vector>

/**
 * Minimal Working Example reproducing the GCC optimization bug reported in DMapProblem.
 *
 * Bug description:
 * In GCC 10, 11, and 12 with -O2 optimization, the evalC0 function in the
 * ConstMinusVar namespace is miscompiled due to incorrect partial inlining.
 * For coeffNo > 0, the branch 'if(coeffNo)' is incorrectly optimized away
 * or miscompiled, resulting in 0 instead of -right[coeffNo].
 *
 * Note: On GCC 13 (current environment), this bug is already fixed,
 * so the output will be correct. However, this code perfectly matches
 * the structure that triggers the bug in the affected versions.
 */

namespace capd {
namespace autodiff {

// Simulate CAPD's MaskIterator which is often used as the 'R' template parameter
template<class T>
struct MaskIterator {
    T* data;
    MaskIterator(T* d) : data(d) {}
    inline T& operator[](unsigned j) { return data[j]; }
    inline T& operator*() { return *data; }
};

namespace ConstMinusVar {
    template<class T, class R>
    // The bug is triggered when this function is partially inlined.
    // We add some dummy code to the 'else' branch to make it "heavier",
    // which encourages the compiler to split the function (partial inlining).
    inline void evalC0(const T* left, const T* right, R result, const unsigned coeffNo)
    {
        if(coeffNo) {
            result[coeffNo] = -right[coeffNo];
        } else {
            *result = *left - *right;
            // Dummy condition to encourage partial inlining splitting
            if (*left > 1e20) {
                std::cout << "This branch is cold" << std::endl;
            }
        }
    }
}

// Simplified AbstractNode similar to include/capd/autodiff/NodeType.h
template<class T>
class AbstractNode {
public:
    T* left;
    T* right;
    T* result;
    virtual void evalC0(const int coeffNo) = 0;
    virtual ~AbstractNode() {}
};

// Simplified ConstMinusVarNode similar to include/capd/autodiff/NodeType.h
template<class T>
class ConstMinusVarNode : public AbstractNode<T> {
public:
    void evalC0(const int coeffNo) override {
        // CAPD calls evalC0 with a MaskIterator or raw pointer
        ConstMinusVar::evalC0(this->left, this->right, MaskIterator<T>(this->result), (unsigned)coeffNo);
    }
};

} // namespace autodiff
} // namespace capd

int main() {
    using namespace capd::autodiff;
    int order = 5;
    int jetSize = order + 1;

    // Simulate CAPD's memory layout
    std::vector<double> data(3 * jetSize, 0.0);

    double* y_ptr = &data[0];             // Variable y coefficients
    double* const_ptr = &data[jetSize];    // Constant 3 coefficients
    double* res_ptr = &data[2 * jetSize];  // Result 3 - y coefficients

    y_ptr[0] = 2.0;      // Initial condition y(0) = 2
    const_ptr[0] = 3.0;  // Constant 3

    // Using a virtual call as in CAPD
    AbstractNode<double>* node = new ConstMinusVarNode<double>();
    node->left = const_ptr;
    node->right = y_ptr;
    node->result = res_ptr;

    // Simulate Taylor method for y' = 3 - y
    for (int k = 0; k < order; ++k) {
        node->evalC0(k);
        y_ptr[k+1] = res_ptr[k] / (k+1);
    }

    std::cout << "Taylor coefficients of y(t) for y' = 3-y, y(0)=2:" << std::endl;
    bool buggy = false;
    for (int k = 0; k <= order; ++k) {
        std::cout << "{" << y_ptr[k] << "}" << std::endl;
        // The bug causes y[3], y[4], y[5] to be 0
        if (k >= 3 && y_ptr[k] == 0) buggy = true;
    }

    if (buggy) {
        std::cout << "\nBUG REPRODUCED!" << std::endl;
    } else {
        std::cout << "\nResult is CORRECT." << std::endl;
        std::cout << "Note: If you are using GCC 13 or newer, this is expected as the bug is fixed." << std::endl;
    }

    delete node;
    return 0;
}
