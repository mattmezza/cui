/* SPDX-License-Identifier: MIT */
#ifndef CUI_DOCK_AXIS_INTERNAL_H
#define CUI_DOCK_AXIS_INTERNAL_H
#include "cui/cui_dock.h"
#include <math.h>

static inline double cui_dock_axis_binary(double extent, double ratio, double first,
                                          double second) {
    const double minimum = first + second;
    return minimum <= extent ? fmin(fmax(extent * ratio, first), extent - second)
                             : extent * first / minimum;
}

static inline double cui_dock_axis_desired(double extent, size_t count, size_t unknown,
                                           double known, cui_dock_slot_size slot, double minimum) {
    double desired;
    if (count == 1)
        desired = extent;
    else if (!unknown)
        desired = known > 0 ? extent * slot.size / known : extent / count;
    else if (slot.has_size)
        desired = known > extent ? extent * slot.size / known : slot.size;
    else
        desired = fmax(0, extent - known) / unknown;
    return fmax(desired, minimum);
}

static inline double cui_dock_axis_share(double extent, double minsum, double desired_total,
                                         double minimum, double desired) {
    if (minsum > extent)
        return extent * minimum / minsum;
    if (desired_total > extent && desired_total > minsum)
        return minimum + fmax(0, desired - minimum) * (extent - minsum) / (desired_total - minsum);
    return desired;
}
#endif
