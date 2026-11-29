// SPDX-License-Identifier: MIT

// The values of a modulator's sources (SoundFont 2.04, section 8.2.1): the concave and convex curves, and the value of
// a source by its direction, its polarity and its curve type.

#pragma once

#include <cstdint>

namespace seqlib::sf2
{

// The concave curve at `index`, from 0 at 0 to 1 at 127. A fraction counts as the whole value below it. At a whole
// value v, the curve is -20/96 log10(((127 - v) / 127)^2), which equals -5/12 log10((127 - v) / 127). An index below 0
// gives 0, and one of 127 or more gives 1.
double ConcaveCurve(double index);

// The convex curve at `index`, from 0 at 0 to 1 at 127: 1 - ConcaveCurve(127 - v) at a whole value v. A fraction
// counts as the whole value below it. An index below 0 gives 0, and one of 127 or more gives 1.
double ConvexCurve(double index);

// The value of a source with the flags of `source` at `x`, the controller's value from 0 to 1. kNegative turns x into
// 1 - x. A unipolar source runs from 0 to 1, and a kBipolar one from -1 to 1. The concave and convex curves of a
// unipolar source take 127 x. A bipolar curve takes each half of the range from its middle, as a unipolar curve over
// 127. The switch gives the top of the range from x = 0.5 on, and the bottom below it. The type reads from the low two
// bits of the curve's field: the four types that the specification defines.
double SourceValue(uint16_t source, double x);

// SourceValue of `source` at a 7-bit value `value` from 0 to 127, which counts as x = value / 128 (section 8.2.1).
double SourceValueAt(uint16_t source, int value);

} // namespace seqlib::sf2
