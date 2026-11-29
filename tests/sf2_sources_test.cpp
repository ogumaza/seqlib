// SPDX-License-Identifier: MIT

// Tests of seqlib/sf2/sources.h and the default velocity modulator of seqlib/sf2/soundfont.h. The expected values come
// from the curves of SoundFont 2.04, section 8.2.1: the concave curve is -20/96 log10(((127 - v) / 127)^2) at a whole
// value v, the convex curve is 1 minus the concave curve of 127 - v, and a 7-bit value v counts as v / 128.

#include <cmath>

#include "seqlib/sf2/soundfont.h"
#include "seqlib/sf2/sources.h"
#include "test.h"

namespace
{

namespace sf2 = seqlib::sf2;

// The concave curve of section 8.2.1 at a whole value `v` from 0 to 126.
double Concave(int v)
{
    return -20.0 / 96.0 * std::log10(std::pow((127.0 - v) / 127.0, 2.0));
}

bool Near(double a, double b)
{
    return std::abs(a - b) < 1e-12;
}

SEQLIB_TEST(sf2_sources, CurvesFollowTheSpecification)
{
    bool concave = true;
    bool convex = true;
    for (int v = 0; v < 127; v++)
    {
        concave = concave && Near(sf2::ConcaveCurve(v), Concave(v)) && Near(sf2::ConcaveCurve(v + 0.75), Concave(v));
        convex = convex && Near(sf2::ConvexCurve(v), v == 0 ? 0.0 : 1.0 - Concave(127 - v));
    }

    SEQLIB_CHECK(concave);
    SEQLIB_CHECK(convex);
    SEQLIB_CHECK(sf2::ConcaveCurve(-1.0) == 0.0 && sf2::ConcaveCurve(127.0) == 1.0 && sf2::ConcaveCurve(200.0) == 1.0);
    SEQLIB_CHECK(sf2::ConvexCurve(-1.0) == 0.0 && sf2::ConvexCurve(127.0) == 1.0);
}

SEQLIB_TEST(sf2_sources, NegativeVelocitySources)
{
    bool linear = true;
    bool concave = true;
    for (int v = 1; v <= 127; v++)
    {
        linear = linear && Near(sf2::SourceValueAt(sf2::kSrcVelocityLinearNegative, v), 1.0 - v / 128.0);
        concave = concave && Near(sf2::SourceValueAt(sf2::kSrcVelocityConcaveNegative, v),
                                  v == 127 ? 0.0 : -(5.0 / 12.0) * std::log10(v / 127.0));
    }

    SEQLIB_CHECK(linear);
    SEQLIB_CHECK(concave);
    SEQLIB_CHECK(sf2::kSrcVelocityConcaveNegative == 0x0502);
}

SEQLIB_TEST(sf2_sources, PolaritiesAndSwitch)
{
    const uint16_t kBipolar = sf2::kController | sf2::kBipolar | 1;
    const uint16_t kSwitch = sf2::kController | sf2::kSwitch | 1;

    SEQLIB_CHECK(Near(sf2::SourceValue(kBipolar, 0.0), -1.0) && Near(sf2::SourceValue(kBipolar, 0.75), 0.5));
    SEQLIB_CHECK(Near(sf2::SourceValue(kBipolar | sf2::kNegative, 0.75), -0.5));
    SEQLIB_CHECK(Near(sf2::SourceValue(kBipolar | sf2::kConcave, 0.75), Concave(63)) &&
                 Near(sf2::SourceValue(kBipolar | sf2::kConcave, 0.25), -Concave(63)));
    SEQLIB_CHECK(sf2::SourceValue(kSwitch, 0.49) == 0.0 && sf2::SourceValue(kSwitch, 0.5) == 1.0);
    SEQLIB_CHECK(sf2::SourceValue(kSwitch | sf2::kNegative, 0.25) == 1.0);
    SEQLIB_CHECK(sf2::SourceValue(kSwitch | sf2::kBipolar, 0.25) == -1.0);
}

SEQLIB_TEST(sf2_sources, DefaultVelocityModulator)
{
    const sf2::Modulator& m = sf2::kVelocityToAttenuation;

    SEQLIB_CHECK(m.source == sf2::kSrcVelocityConcaveNegative && m.dest == sf2::kInitialAttenuation);
    SEQLIB_CHECK(m.amount == 960 && sf2::kDefaultVelocityAttenuation == 960);
    SEQLIB_CHECK(m.amount_source == sf2::kNoController && m.transform == sf2::kLinear);
}

} // namespace
