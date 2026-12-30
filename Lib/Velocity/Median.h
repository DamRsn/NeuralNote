#ifndef Median_h
#define Median_h

#include <algorithm>
#include <cstddef>
#include <vector>

/** @param inValues At least one value. */
inline double median(std::vector<double> inValues)
{
    const auto middle = inValues.begin() + static_cast<std::ptrdiff_t>(inValues.size() / 2);
    std::nth_element(inValues.begin(), middle, inValues.end());

    if (inValues.size() % 2 == 1) {
        return *middle;
    }

    return 0.5 * (*middle + *std::max_element(inValues.begin(), middle));
}

#endif // Median_h
