// SPDX-License-Identifier: MIT

// The values of a modulator's sources (see sources.h).

#include "seqlib/sf2/sources.h"

#include <cmath>
#include <cstdint>

#include "seqlib/sf2/soundfont.h"

namespace seqlib::sf2
{
namespace
{

// The four curve types of section 8.2.1, from the low two bits of the curve's field.
enum class Curve
{
    kLinear = 0,
    kConcave = 1,
    kConvex = 2,
    kSwitch = 3,
};

// A bipolar source's value at `x` on the unipolar curve `curve` over 127: each half of the range from its middle.
template <typename Unipolar>
double BipolarCurve(double x, Unipolar curve)
{
    return x > 0.5 ? curve(127.0 * 2.0 * (x - 0.5)) : -curve(127.0 * 2.0 * (0.5 - x));
}

} // namespace

double ConcaveCurve(double index)
{
    if (index < 0.0)
    {
        return 0.0;
    }
    if (index >= 127.0)
    {
        return 1.0;
    }

    const int point = static_cast<int>(index);
    return point == 0 ? 0.0 : -(5.0 / 12.0) * std::log10((127.0 - point) / 127.0);
}

double ConvexCurve(double index)
{
    if (index < 0.0)
    {
        return 0.0;
    }
    if (index >= 127.0)
    {
        return 1.0;
    }

    const int point = static_cast<int>(index);
    return point == 0 ? 0.0 : 1.0 + (5.0 / 12.0) * std::log10(point / 127.0);
}

double SourceValue(uint16_t source, double x)
{
    const bool negative = (source & kNegative) != 0;
    const bool bipolar = (source & kBipolar) != 0;
    switch (static_cast<Curve>(source >> 10 & 3))
    {
    case Curve::kLinear:
        if (bipolar)
        {
            return negative ? 1.0 - 2.0 * x : 2.0 * x - 1.0;
        }

        return negative ? 1.0 - x : x;

    case Curve::kConcave:
        if (bipolar)
        {
            const double side = BipolarCurve(x, ConcaveCurve);
            return negative ? -side : side;
        }

        return ConcaveCurve(127.0 * (negative ? 1.0 - x : x));

    case Curve::kConvex:
        if (bipolar)
        {
            const double side = BipolarCurve(x, ConvexCurve);
            return negative ? -side : side;
        }

        return ConvexCurve(127.0 * (negative ? 1.0 - x : x));

    case Curve::kSwitch:
        break;
    }

    const bool high = x >= 0.5;
    if (bipolar)
    {
        return high != negative ? 1.0 : -1.0;
    }

    return high != negative ? 1.0 : 0.0;
}

double SourceValueAt(uint16_t source, int value)
{
    return SourceValue(source, value / 128.0);
}

} // namespace seqlib::sf2
